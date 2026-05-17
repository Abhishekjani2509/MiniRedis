#pragma once
#include "miniredis/config.hpp"
#include "miniredis/connection.hpp"
#include "miniredis/command_dispatcher.hpp"
#include "miniredis/resp_parser.hpp"
#include <csignal>
#include <deque>
#include <memory>
#include <unordered_map>
namespace miniredis {
struct Metrics { uint64_t accepted=0, commands=0, errors=0, bytes_in=0, bytes_out=0, rejected=0, output_limits=0; };
class EventLoop {
public:
    explicit EventLoop(Config config);
    void run(const volatile std::sig_atomic_t& stop);
private:
    void acceptClients();
    void closeClient(uint64_t id);
    void interest(uint64_t id);
    void readClient(uint64_t id);
    void writeClient(uint64_t id);
    void schedule(uint64_t id);
    void executeClient(uint64_t id);
    Config config_;
    Socket listener_, epoll_;
    Database db_;
    CommandDispatcher dispatcher_;
    RespParser parser_;
    std::unordered_map<uint64_t,std::unique_ptr<Connection>> clients_;
    std::deque<uint64_t> ready_;
    uint64_t next_id_=1;
    Metrics metrics_;
};
}
