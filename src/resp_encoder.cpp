#include "miniredis/resp_encoder.hpp"
namespace miniredis {
namespace {
bool encode(const Reply& r, std::string& out, std::size_t limit) {
    auto append = [&](std::string_view s) {
        if (s.size() > limit-out.size()) return false;
        out.append(s); return true;
    };
    switch (r.kind) {
    case Reply::Kind::Simple: case Reply::Kind::Error:
        if (r.text.find_first_of("\r\n") != std::string::npos) return false;
        return append(r.kind == Reply::Kind::Simple ? "+" : "-") && append(r.text) && append("\r\n");
    case Reply::Kind::Bulk:
        return append("$"+std::to_string(r.text.size())+"\r\n") && append(r.text) && append("\r\n");
    case Reply::Kind::NullBulk: return append("$-1\r\n");
    case Reply::Kind::Integer: return append(":"+std::to_string(r.integer)+"\r\n");
    case Reply::Kind::Array:
        if (!append("*"+std::to_string(r.elements.size())+"\r\n")) return false;
        for (const auto& item : r.elements) if (!encode(item, out, limit)) return false;
        return true;
    }
    return false;
}
}
std::optional<std::string> encodeResp2(const Reply& reply, std::size_t limit) {
    std::string out;
    if (!encode(reply, out, limit)) return std::nullopt;
    return out;
}
}
