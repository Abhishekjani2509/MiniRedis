#include "miniredis/config.hpp"
#include "miniredis/event_loop.hpp"
#include <csignal>
#include <iostream>
namespace { volatile std::sig_atomic_t stopped=0; void stop(int) { stopped=1; } }
int main(int argc, char** argv) {
    try {
        auto config=miniredis::parseConfig(argc,argv);
        if(config.help) { std::cout<<miniredis::usage()<<"\n"; return 0; }
        if(config.allow_external) std::cerr<<"warning: no authentication; use only on a trusted network\n";
        struct sigaction action{}; action.sa_handler=stop; sigemptyset(&action.sa_mask);
        sigaction(SIGINT,&action,nullptr); sigaction(SIGTERM,&action,nullptr);
        miniredis::EventLoop loop(config); loop.run(stopped);
    } catch(const std::exception& e) { std::cerr<<"event=fatal reason="<<e.what()<<"\n"; return 1; }
}
