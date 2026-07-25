#include "miniredis/resp_parser.hpp"
#include <charconv>
#include <cstdint>
namespace miniredis {
ParseResult RespParser::parse(std::string_view input) const {
    std::size_t pos = 0;
    auto length = [&](char prefix, uint64_t max, uint64_t& result) -> int {
        if (pos >= input.size()) return 0;
        if (input[pos] != prefix) return -1;
        auto end = input.find("\r\n", pos + 1);
        if (end == std::string_view::npos) return input.size()-pos > 24 ? -1 : 0;
        auto field = input.substr(pos+1, end-pos-1);
        if (field.empty() || field.size()>20 || (field.size()>1 && field.front()=='0')) return -1;
        auto [ptr, ec] = std::from_chars(field.data(), field.data()+field.size(), result);
        if (ec != std::errc{} || ptr != field.data()+field.size() || result > max) return -1;
        pos = end + 2;
        return pos <= max_frame_ ? 1 : -1;
    };
    uint64_t argc = 0;
    int state = length('*', 4096, argc);
    if (state < 0 || (state > 0 && argc == 0)) return ProtocolError{"invalid array length"};
    if (state == 0) return NeedMoreData{};
    const auto args_begin=pos;
    // Validate the complete frame before allocating or copying any arguments.
    // Fragmented MSET requests can otherwise recopy large completed bulk strings
    // every time a later argument arrives in another TCP fragment.
    for (uint64_t i = 0; i < argc; ++i) {
        uint64_t len = 0;
        state = length('$', max_frame_, len);
        if (state < 0) return ProtocolError{"invalid bulk length"};
        if (state == 0) return NeedMoreData{};
        if (pos > max_frame_ || max_frame_-pos < 2 || len > max_frame_-pos-2)
            return ProtocolError{"frame exceeds input limit"};
        if (input.size()-pos < len+2) return NeedMoreData{};
        if (input.substr(pos+len, 2) != "\r\n") return ProtocolError{"invalid bulk terminator"};
        pos += len+2;
    }
    const auto consumed=pos;
    std::vector<std::string> args;
    args.reserve(argc);
    pos=args_begin;
    for (uint64_t i=0;i<argc;++i) {
        uint64_t len=0;
        length('$', max_frame_, len); // Already validated against this immutable view.
        args.emplace_back(input.substr(pos,len));
        pos+=len+2;
    }
    return Complete{std::move(args), consumed};
}
}
