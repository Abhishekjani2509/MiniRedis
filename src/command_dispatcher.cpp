#include "miniredis/command_dispatcher.hpp"
#include <algorithm>
#include "miniredis/integer.hpp"
namespace miniredis {
Reply CommandDispatcher::execute(std::span<const std::string> args, std::size_t reply_limit) {
    if (args.empty()) return Reply::error("ERR empty command");
    std::string cmd = args[0];
    for (auto& c : cmd) if (c >= 'A' && c <= 'Z') c += 'a'-'A';
    auto arity = [&] { return Reply::error("ERR wrong number of arguments for '"+cmd+"' command"); };
    if (cmd == "ping") {
        if (args.size() == 1) return Reply::simple("PONG");
        if (args.size() == 2) return Reply::bulk(args[1]);
        return arity();
    }
    if (cmd == "echo") { if (args.size()!=2) return arity(); return Reply::bulk(args[1]); }
    if (cmd == "set") {
        if (args.size()<3) return arity();
        if (args.size()!=3) return Reply::error("ERR syntax error");
        if(!db_.set(args[1], args[2])) return Reply::error("ERR database key limit reached");
        return Reply::simple("OK");
    }
    if (cmd == "get") {
        if (args.size()!=2) return arity();
        auto value = db_.get(args[1]); return value ? Reply::bulk(std::move(*value)) : Reply::null();
    }
    if (cmd == "del" || cmd == "exists") {
        if (args.size()<2) return arity();
        return Reply::number(cmd=="del" ? db_.del(args.subspan(1)) : db_.exists(args.subspan(1)));
    }
    if (cmd == "incr" || cmd == "decr") {
        if (args.size()!=2) return arity();
        auto result = db_.incrBy(args[1], cmd=="incr" ? 1 : -1);
        return result ? Reply::number(*result) : Reply::error(result.error());
    }
    if (cmd == "mget") {
        if(args.size()<2) return arity();
        std::vector<Reply> values; std::size_t bytes=32;
        for(const auto& key:args.subspan(1)) {
            auto value=db_.get(key);
            auto size=value ? value->size()+32 : 5;
            if(bytes>reply_limit || size>reply_limit-bytes) return Reply::error("ERR response exceeds output limit");
            bytes+=size; values.push_back(value ? Reply::bulk(std::move(*value)) : Reply::null());
        }
        return Reply::array(std::move(values));
    }
    if (cmd == "mset") {
        if(args.size()<3 || args.size()%2==0) return arity();
        if(!db_.canSetPairs(args.subspan(1))) return Reply::error("ERR database key limit reached");
        for(std::size_t i=1;i<args.size();i+=2) db_.set(args[i],args[i+1]);
        return Reply::simple("OK");
    }
    if (cmd == "expire") {
        if (args.size()!=3) return arity();
        auto seconds=parseInteger(args[2]);
        if(!seconds) return Reply::error("ERR value is not an integer or out of range");
        auto result=db_.expire(args[1],*seconds);
        return result ? Reply::number(*result) : Reply::error(result.error());
    }
    if (cmd == "ttl" || cmd == "persist") {
        if(args.size()!=2) return arity();
        return Reply::number(cmd=="ttl" ? db_.ttlSeconds(args[1]) : db_.persist(args[1]));
    }
    if (cmd == "dbsize") { if (args.size()!=1) return arity(); return Reply::number(db_.size()); }
    if (cmd == "flushdb") { if (args.size()!=1) return arity(); db_.clear(); return Reply::simple("OK"); }
    return Reply::error("ERR unknown command");
}
}
