#include "miniredis/version.hpp"
#include <gtest/gtest.h>
TEST(Build, Version) { EXPECT_EQ(miniredis::version(), "0.1.0"); }
