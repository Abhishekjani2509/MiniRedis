#include "miniredis/command_dispatcher.hpp"
#include <algorithm>
namespace miniredis {
Reply CommandDispatcher::execute(std::span<const std::string> args) {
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
        db_.set(args[1], args[2]); return Reply::simple("OK");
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
    if (cmd == "dbsize") { if (args.size()!=1) return arity(); return Reply::number(db_.size()); }
    if (cmd == "flushdb") { if (args.size()!=1) return arity(); db_.clear(); return Reply::simple("OK"); }
    return Reply::error("ERR unknown command");
}
}
