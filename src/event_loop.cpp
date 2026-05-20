#include "miniredis/event_loop.hpp"
#include "miniredis/resp_encoder.hpp"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <cerrno>
#include <algorithm>
#include <chrono>
#include <vector>
#include <iostream>
#include <system_error>
namespace miniredis {
EventLoop::EventLoop(Config config) : config_(std::move(config)), listener_(listenTcp(config_.bind,config_.port)),
    epoll_(epoll_create1(EPOLL_CLOEXEC)), dispatcher_(db_), parser_(config_.max_input) {
    if (epoll_.get()<0) throw std::system_error(errno,std::generic_category(),"epoll_create1");
    epoll_event ev{}; ev.events=EPOLLIN; ev.data.u64=0;
    if(epoll_ctl(epoll_.get(),EPOLL_CTL_ADD,listener_.get(),&ev)<0)
        throw std::system_error(errno,std::generic_category(),"epoll add listener");
}
void EventLoop::acceptClients() {
    for (int i=0;i<64;++i) {
        Socket fd(accept4(listener_.get(),nullptr,nullptr,SOCK_NONBLOCK|SOCK_CLOEXEC));
        if(fd.get()<0) { if(errno==EINTR) continue; return; }
        if(clients_.size()>=config_.max_clients) { ++metrics_.rejected; continue; }
        int no_delay=1;
        if(setsockopt(fd.get(),IPPROTO_TCP,TCP_NODELAY,&no_delay,sizeof(no_delay))<0) { ++metrics_.rejected; continue; }
        const auto id=next_id_++;
        epoll_event ev{}; ev.events=EPOLLIN|EPOLLRDHUP; ev.data.u64=id;
        if(epoll_ctl(epoll_.get(),EPOLL_CTL_ADD,fd.get(),&ev)<0) { ++metrics_.rejected; continue; }
        clients_.emplace(id,std::make_unique<Connection>(std::move(fd),config_.max_input,config_.max_output));
        ++metrics_.accepted;
    }
}
void EventLoop::closeClient(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end()) return;
    epoll_ctl(epoll_.get(),EPOLL_CTL_DEL,it->second->socket.get(),nullptr);
    clients_.erase(it);
}
void EventLoop::interest(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end()) return;
    auto& c=*it->second;
    if ((c.close_after_flush || (c.read_eof && c.input.size()==0)) && c.output.size()==0) { closeClient(id); return; }
    epoll_event ev{}; ev.data.u64=id;
    if(!c.read_eof && !c.close_after_flush) ev.events|=EPOLLIN|EPOLLRDHUP;
    if(c.output.size()) ev.events|=EPOLLOUT;
    if(epoll_ctl(epoll_.get(),EPOLL_CTL_MOD,c.socket.get(),&ev)<0) closeClient(id);
}
void EventLoop::readClient(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end()) return;
    auto& c=*it->second; if(c.read_eof || c.close_after_flush) return;
    char bytes[16384]; std::size_t budget=65536;
    while(budget && c.input.remaining()) {
        auto n=recv(c.socket.get(),bytes,std::min({sizeof(bytes),budget,c.input.remaining()}),0);
        if(n>0) { c.input.append(std::string_view(bytes,n)); budget-=n; metrics_.bytes_in+=n; }
        else if(n==0) { c.read_eof=true; break; }
        else if(errno==EINTR) continue;
        else if(errno==EAGAIN || errno==EWOULDBLOCK) break;
        else { closeClient(id); return; }
    }
}
void EventLoop::writeClient(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end()) return;
    auto& c=*it->second; std::size_t budget=65536;
    while(c.output.size() && budget) {
        auto pending=c.output.view();
        auto n=send(c.socket.get(),pending.data(),std::min(pending.size(),budget),MSG_NOSIGNAL);
        if(n>0) { c.output.consume(n); budget-=n; metrics_.bytes_out+=n; }
        else if(n<0 && errno==EINTR) continue;
        else if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) break;
        else { closeClient(id); return; }
    }
}
void EventLoop::schedule(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end() || it->second->queued) return;
    it->second->queued=true; ready_.push_back(id);
}
void EventLoop::executeClient(uint64_t id) {
    auto it=clients_.find(id); if(it==clients_.end()) return;
    auto& c=*it->second; if(c.close_after_flush) return;
    for(int n=0;n<64;++n) {
        auto result=parser_.parse(c.input.view());
        if(auto* command=std::get_if<Complete>(&result)) {
            auto encoded=encodeResp2(dispatcher_.execute(command->args,config_.max_output),c.output.remaining());
            c.input.consume(command->bytes_consumed); ++metrics_.commands;
            if(!encoded || !c.output.append(*encoded)) { ++metrics_.output_limits; closeClient(id); return; }
            if(!c.input.size()) return;
        } else if(std::holds_alternative<ProtocolError>(result) || !c.input.remaining()) {
            ++metrics_.errors; c.close_after_flush=true;
            if(!c.output.append("-ERR Protocol error\r\n")) closeClient(id);
            return;
        } else {
            if(c.read_eof) c.close_after_flush=true;
            return;
        }
    }
    // Buffered work must run again even if the kernel has no further readable bytes.
    if(c.input.size()) schedule(id);
}
void EventLoop::run(const volatile std::sig_atomic_t& stop) {
    if(config_.log_level=="info" || config_.log_level=="debug") std::cout << "event=start bind=" << config_.bind << " port=" << config_.port << " max_input=" << config_.max_input << " max_output=" << config_.max_output << " max_clients=" << config_.max_clients << std::endl;
    epoll_event events[128];
    while(!stop) {
        int count=epoll_wait(epoll_.get(),events,128,ready_.empty() ? 20 : 0);
        if(count<0) { if(errno==EINTR) continue; throw std::system_error(errno,std::generic_category(),"epoll_wait"); }
        for(int i=0;i<count;++i) {
            auto id=events[i].data.u64;
            if(id==0) { acceptClients(); continue; }
            if(events[i].events&EPOLLERR) { closeClient(id); continue; }
            if(events[i].events&(EPOLLIN|EPOLLRDHUP|EPOLLHUP)) readClient(id);
            schedule(id);
            if(events[i].events&EPOLLOUT) writeClient(id);
            interest(id);
        }
        const auto turns=ready_.size();
        for(std::size_t i=0;i<turns;++i) {
            const auto id=ready_.front(); ready_.pop_front();
            auto it=clients_.find(id); if(it==clients_.end()) continue;
            it->second->queued=false;
            executeClient(id); writeClient(id); interest(id);
        }
        db_.expireSome(64);
    }
    listener_=Socket{};
    // Stop accepting; give already queued replies a bounded opportunity to drain.
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(100);
    while(!clients_.empty() && std::chrono::steady_clock::now()<deadline) {
        int count=epoll_wait(epoll_.get(),events,128,5);
        if(count<0 && errno!=EINTR) break;
        for(int i=0;i<count;++i) { auto id=events[i].data.u64; writeClient(id); }
        std::vector<uint64_t> done;
        for(auto& [id,c]:clients_) if(c->output.size()==0) done.push_back(id);
        for(auto id:done) closeClient(id);
    }
    clients_.clear();
    if(config_.log_level=="info" || config_.log_level=="debug") std::cout << "event=stop connections_total=" << metrics_.accepted << " commands_total=" << metrics_.commands
              << " protocol_errors_total=" << metrics_.errors << " bytes_in_total=" << metrics_.bytes_in
              << " bytes_out_total=" << metrics_.bytes_out << " rejected_clients_total=" << metrics_.rejected
              << " expired_keys_total=" << db_.expiredCount() << " output_limit_disconnects_total=" << metrics_.output_limits << std::endl;
}
}
