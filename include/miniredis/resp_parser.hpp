#pragma once
#include <string>
#include <string_view>
#include <variant>
#include <vector>
namespace miniredis {
struct NeedMoreData {};
struct ProtocolError { std::string message; };
struct Complete { std::vector<std::string> args; std::size_t bytes_consumed; };
using ParseResult = std::variant<NeedMoreData, ProtocolError, Complete>;
class RespParser {
public:
    explicit RespParser(std::size_t max_frame = 1048576) : max_frame_(max_frame) {}
    ParseResult parse(std::string_view input) const;
private:
    std::size_t max_frame_;
};
}
