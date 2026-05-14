#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
namespace miniredis {
struct Config {
    std::string bind = "127.0.0.1", log_level = "info";
    uint16_t port = 6380;
    std::size_t max_clients = 10000, max_input = 1048576, max_output = 4194304;
    bool help = false, allow_external = false;
};
Config parseConfig(int argc, char** argv);
std::string usage();
}
