#pragma once
#include "miniredis/socket.hpp"
#include <stdexcept>
#include <string>
#include <string_view>
namespace miniredis {
class Buffer {
public:
    explicit Buffer(std::size_t limit) : limit_(limit) {}
    std::string_view view() const { return std::string_view(data_).substr(offset_); }
    std::size_t size() const { return data_.size() - offset_; }
    std::size_t remaining() const { return limit_ - size(); }
    bool append(std::string_view bytes) {
        if (bytes.size() > remaining()) return false;
        if (offset_ && (offset_ >= data_.size()/2 || data_.size()+bytes.size() > limit_)) {
            data_.erase(0, offset_); offset_ = 0;
        }
        data_.append(bytes); return true;
    }
    void consume(std::size_t bytes) {
        if (bytes > size()) throw std::logic_error("buffer over-consume");
        offset_ += bytes;
        if (offset_ == data_.size()) { data_.clear(); offset_ = 0; }
    }
private:
    std::string data_;
    std::size_t offset_ = 0;
    std::size_t limit_;
};
struct Connection {
    Socket socket;
    Buffer input, output;
    bool read_eof = false, close_after_flush = false, queued = false;
    Connection(Socket fd, std::size_t in, std::size_t out)
        : socket(std::move(fd)), input(in), output(out) {}
};
}
