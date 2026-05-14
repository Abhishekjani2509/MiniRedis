#include "miniredis/config.hpp"
#include <arpa/inet.h>
#include <charconv>
#include <stdexcept>
#include <string_view>
namespace miniredis {
std::string usage() { return "miniredis-server [--bind 127.0.0.1] [--port 6380] [--max-clients 10000] [--max-input-bytes 1048576] [--max-output-bytes 4194304] [--log-level info|debug|warn|error] [--allow-external-bind] [--help]"; }
Config parseConfig(int argc, char** argv) {
    Config c;
    for (int i=1; i<argc; ++i) {
        std::string_view flag(argv[i]);
        if (flag=="--help") { c.help=true; continue; }
        if (flag=="--allow-external-bind") { c.allow_external=true; continue; }
        if (++i>=argc) throw std::invalid_argument("missing option value");
        std::string_view value(argv[i]);
        if (flag=="--bind") c.bind=value;
        else if (flag=="--log-level") {
            if (value!="info" && value!="debug" && value!="warn" && value!="error") throw std::invalid_argument("invalid log level");
            c.log_level=value;
        } else {
            std::size_t n=0; auto [end,error]=std::from_chars(value.data(),value.data()+value.size(),n);
            if (error!=std::errc{} || end!=value.data()+value.size() || n==0) throw std::invalid_argument("invalid numeric option");
            if (flag=="--port" && n<=65535) c.port=static_cast<uint16_t>(n);
            else if (flag=="--max-clients" && n<=100000) c.max_clients=n;
            else if (flag=="--max-input-bytes" && n>=64 && n<=67108864) c.max_input=n;
            else if (flag=="--max-output-bytes" && n>=64 && n<=67108864) c.max_output=n;
            else throw std::invalid_argument("unknown option or value outside limits");
        }
    }
    in_addr addr{};
    if(inet_pton(AF_INET,c.bind.c_str(),&addr)!=1) throw std::invalid_argument("invalid IPv4 address");
    if ((ntohl(addr.s_addr)>>24)!=127 && !c.allow_external) throw std::invalid_argument("non-loopback bind requires --allow-external-bind");
    return c;
}
}
