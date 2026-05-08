#include "miniredis/database.hpp"
#include <gtest/gtest.h>
#include <array>
using miniredis::Database;
TEST(Storage, MissingOverwriteDelete) {
    Database db;
    EXPECT_FALSE(db.get("missing"));
    db.set("key", "first"); db.set("key", "second");
    EXPECT_EQ(db.get("key"), "second"); EXPECT_EQ(db.size(), 1);
    std::array<std::string, 3> keys{"key", "key", "missing"};
    EXPECT_EQ(db.exists(keys), 2); EXPECT_EQ(db.del(keys), 1);
    EXPECT_FALSE(db.get("key")); EXPECT_EQ(db.size(), 0);
}
TEST(Storage, BinaryAndEmptyStrings) {
    Database db; const std::string key("a\0b", 3), value("x\r\n\0z", 5);
    db.set(key, value); db.set("", "");
    EXPECT_EQ(db.get(key), value); EXPECT_EQ(db.get(""), "");
    db.clear(); EXPECT_EQ(db.size(), 0);
}
