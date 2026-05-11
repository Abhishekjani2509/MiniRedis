#pragma once
#include "miniredis/reply.hpp"
#include <optional>
namespace miniredis {
std::optional<std::string> encodeResp2(const Reply& reply, std::size_t limit = 4194304);
}
