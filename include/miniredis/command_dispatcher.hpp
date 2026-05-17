#pragma once
#include "miniredis/database.hpp"
#include "miniredis/reply.hpp"
namespace miniredis {
class CommandDispatcher {
public:
    explicit CommandDispatcher(Database& db) : db_(db) {}
    Reply execute(std::span<const std::string> args, std::size_t reply_limit = 4194304);
private:
    Database& db_;
};
}
