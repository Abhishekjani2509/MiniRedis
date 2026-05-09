#include "miniredis/socket.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <string>
#include <system_error>
#include <utility>
namespace miniredis {
Socket::~Socket() { if (fd_ >= 0) ::close(fd_); }
Socket::Socket(Socket&& other) noexcept : fd_(other.release()) {}
Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) { if (fd_ >= 0) ::close(fd_); fd_ = other.release(); }
    return *this;
}
int Socket::release() noexcept { return std::exchange(fd_, -1); }
Socket listenTcp(std::string_view address, uint16_t port) {
    Socket fd(::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0));
    if (fd.get() < 0) throw std::system_error(errno, std::generic_category(), "socket");
    int yes = 1;
    if (::setsockopt(fd.get(), SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0)
        throw std::system_error(errno, std::generic_category(), "setsockopt");
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, std::string(address).c_str(), &addr.sin_addr) != 1)
        throw std::invalid_argument("invalid IPv4 bind address");
    if (::bind(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 || ::listen(fd.get(), 128) < 0)
        throw std::system_error(errno, std::generic_category(), "bind/listen");
    return fd;
}
}
