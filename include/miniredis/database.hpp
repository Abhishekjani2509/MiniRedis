#pragma once
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
namespace miniredis {
struct Entry {
    std::string value;
    std::optional<std::chrono::steady_clock::time_point> expires_at;
};
class Database {
public:
    std::size_t size() const noexcept { return store_.size(); }
private:
    std::unordered_map<std::string, Entry> store_;
};
}
