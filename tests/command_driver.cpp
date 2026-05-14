#include "miniredis/command_dispatcher.hpp"
#include "miniredis/resp_parser.hpp"
#include "miniredis/resp_encoder.hpp"
#include <iostream>
#include <iterator>
int main() {
    miniredis::Database db; miniredis::CommandDispatcher dispatch(db); miniredis::RespParser parser;
    std::string input{std::istreambuf_iterator<char>(std::cin), {}};
    std::string_view remaining(input);
    while (!remaining.empty()) {
        auto result = parser.parse(remaining);
        auto* command = std::get_if<miniredis::Complete>(&result);
        if (!command) return 2;
        auto encoded = miniredis::encodeResp2(dispatch.execute(command->args));
        if (!encoded) return 3;
        std::cout << *encoded;
        remaining.remove_prefix(command->bytes_consumed);
    }
}
