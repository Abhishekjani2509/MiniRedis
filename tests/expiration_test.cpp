#include "miniredis/database.hpp"
#include <gtest/gtest.h>
#include <limits>
using namespace miniredis;
struct FakeClock : IClock { int64_t now=100000; int64_t nowMs() const override { return now; } };
TEST(Expiration, BoundariesAndOverwriteRules) {
    auto clock=std::make_shared<FakeClock>(); Database db(clock);
    EXPECT_EQ(db.ttlSeconds("k"),-2); db.set("k","1"); EXPECT_EQ(db.ttlSeconds("k"),-1);
    EXPECT_TRUE(db.expire("k",2).value()); EXPECT_EQ(db.ttlSeconds("k"),2);
    clock->now+=501; EXPECT_EQ(db.ttlSeconds("k"),1);
    EXPECT_EQ(db.incrBy("k",1).value(),2); EXPECT_EQ(db.ttlSeconds("k"),1);
    db.set("k","3"); EXPECT_EQ(db.ttlSeconds("k"),-1); EXPECT_EQ(db.expiryRecords(),0);
    EXPECT_TRUE(db.expire("k",1).value()); clock->now+=1000;
    EXPECT_FALSE(db.get("k")); EXPECT_EQ(db.ttlSeconds("k"),-2);
    db.set("k","1"); EXPECT_TRUE(db.expire("k",0).value()); EXPECT_FALSE(db.get("k"));
}
TEST(Expiration, BoundedCleanupAndIndexMemory) {
    auto clock=std::make_shared<FakeClock>(); Database db(clock);
    db.set("k","x");
    for(int i=0;i<10000;++i) ASSERT_TRUE(db.expire("k",3600).value());
    EXPECT_EQ(db.expiryRecords(),1); EXPECT_TRUE(db.persist("k")); EXPECT_EQ(db.expiryRecords(),0);
    EXPECT_FALSE(db.persist("k"));
    for(int i=0;i<100;++i) { auto k=std::to_string(i); db.set(k,"x"); db.expire(k,1); }
    clock->now+=1001; EXPECT_EQ(db.expireSome(7),7); EXPECT_EQ(db.expiryRecords(),93);
    EXPECT_EQ(db.size(),1); EXPECT_EQ(db.expiryRecords(),0);
    EXPECT_FALSE(db.expire("k",std::numeric_limits<int64_t>::max())); EXPECT_EQ(db.get("k"),"x");
    EXPECT_FALSE(db.expire("k",std::numeric_limits<int64_t>::min())); EXPECT_EQ(db.get("k"),"x");
    db.clear(); EXPECT_EQ(db.expiryRecords(),0);
}
TEST(Expiration, EveryReadAndMutationTreatsExpiredAsMissing) {
    auto clock=std::make_shared<FakeClock>(); Database db(clock);
    for(auto key : {"a","b","c"}) { db.set(key,"9"); db.expire(key,1); }
    clock->now+=1000;
    std::vector<std::string> keys{"a","a"}; EXPECT_EQ(db.exists(keys),0);
    keys={"b"}; EXPECT_EQ(db.del(keys),0); EXPECT_EQ(db.incrBy("c",1).value(),1);
}

TEST(Expiration, OverwriteAtCapacityRemovesOnlyItsExpiry) {
    auto clock=std::make_shared<FakeClock>(); Database db(clock,1);
    const std::string key(64,'k');
    ASSERT_TRUE(db.set(key,"old"));
    for (int i=0;i<1000;++i) {
        ASSERT_TRUE(db.expire(key,1).value());
        ASSERT_TRUE(db.set(key,std::to_string(i)));
        EXPECT_EQ(db.expiryRecords(),0);
    }
    EXPECT_FALSE(db.set("another","value"));
    clock->now+=1001;
    EXPECT_EQ(db.expireSome(64),0);
    EXPECT_EQ(db.get(key),"999");
    EXPECT_EQ(db.ttlSeconds(key),-1);
    EXPECT_EQ(db.expiredCount(),0);
}
