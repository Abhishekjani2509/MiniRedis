#include "miniredis/command_dispatcher.hpp"
#include "miniredis/resp_encoder.hpp"
#include <gtest/gtest.h>
using namespace miniredis;
TEST(Commands, IntegerOverflowPreservesValue) {
    Database db; db.set("n", "9223372036854775807");
    EXPECT_FALSE(db.incrBy("n", 1)); EXPECT_EQ(db.get("n"), "9223372036854775807");
    db.set("n", "-9223372036854775808"); EXPECT_FALSE(db.incrBy("n", -1));
    for (const auto& s : {"01", "-0", "+1", "1 ", "", "9223372036854775808"}) {
        db.set("n", s); EXPECT_FALSE(db.incrBy("n", 1)) << s; EXPECT_EQ(db.get("n"), s);
    }
    EXPECT_EQ(db.incrBy("new", -1).value(), -1);
}
TEST(Commands, ArityAndOptionsDoNotMutate) {
    Database db; CommandDispatcher d(db);
    std::vector<std::string> args{"SET","key","value","NX"};
    EXPECT_EQ(d.execute(args).kind, Reply::Kind::Error); EXPECT_FALSE(db.get("key"));
    args = {"pInG"}; EXPECT_EQ(encodeResp2(d.execute(args)), "+PONG\r\n");
    args = {"GET"}; EXPECT_EQ(d.execute(args).kind, Reply::Kind::Error);
    args = {"x\r\n"}; EXPECT_EQ(encodeResp2(d.execute(args)), "-ERR unknown command\r\n");
}

TEST(Commands, KeyLimitRejectsWholeMset) {
    Database db(std::make_shared<SteadyClock>(),2); CommandDispatcher d(db);
    db.set("existing","old");
    std::vector<std::string> args{"MSET","existing","new","a","1","b","2"};
    EXPECT_EQ(d.execute(args).kind,Reply::Kind::Error); EXPECT_EQ(db.get("existing"),"old");
    EXPECT_EQ(db.size(),1);
    args={"MSET","a","1","a","2"}; EXPECT_EQ(d.execute(args).kind,Reply::Kind::Simple);
    EXPECT_EQ(db.get("a"),"2"); EXPECT_FALSE(db.set("overflow","x"));
}
