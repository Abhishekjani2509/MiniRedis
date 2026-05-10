#include "miniredis/socket.hpp"
#include "miniredis/connection.hpp"
#include <gtest/gtest.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
using namespace miniredis;
TEST(Network, SocketMoveClosesExactlyOnce) {
    int fds[2]; ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
    Socket peer(fds[1]);
    { Socket first(fds[0]); Socket second(std::move(first)); EXPECT_EQ(first.get(), -1); EXPECT_EQ(second.get(), fds[0]); }
    EXPECT_EQ(fcntl(fds[0], F_GETFD), -1); EXPECT_EQ(errno, EBADF);
}
TEST(Network, ListenerNonblockingAndCloseOnExec) {
    auto fd = listenTcp("127.0.0.1", 0);
    EXPECT_NE(fcntl(fd.get(), F_GETFL) & O_NONBLOCK, 0);
    EXPECT_NE(fcntl(fd.get(), F_GETFD) & FD_CLOEXEC, 0);
    EXPECT_THROW(listenTcp("invalid", 0), std::invalid_argument);
}
TEST(Network, BuffersPreserveSuffixAndBounds) {
    Buffer b(8); EXPECT_TRUE(b.append("abcdef")); b.consume(4);
    EXPECT_EQ(b.view(), "ef"); EXPECT_TRUE(b.append("123456"));
    EXPECT_EQ(b.view(), "ef123456"); EXPECT_FALSE(b.append("x"));
    EXPECT_THROW(b.consume(9), std::logic_error); b.consume(8);
    EXPECT_EQ(b.size(), 0); EXPECT_TRUE(b.append(std::string("a\0b",3)));
    EXPECT_EQ(b.size(), 3);
}
