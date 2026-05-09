#pragma once
#include <cstdint>
#include <string_view>
namespace miniredis {
class Socket {
public:
    explicit Socket(int fd = -1) noexcept : fd_(fd) {}
    ~Socket();
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;
    int get() const noexcept { return fd_; }
    int release() noexcept;
private:
    int fd_;
};
Socket listenTcp(std::string_view address, uint16_t port);
}
