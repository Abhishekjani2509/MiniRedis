#pragma once
#include <chrono>
#include <expected>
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
    void set(std::string key, std::string value);
    std::optional<std::string> get(std::string_view key);
    int64_t del(std::span<const std::string> keys);
    int64_t exists(std::span<const std::string> keys);
    std::expected<int64_t, std::string> incrBy(std::string_view key, int64_t delta);
    void clear() { store_.clear(); }
    std::size_t size() const noexcept { return store_.size(); }
private:
    std::unordered_map<std::string, Entry> store_;
};
}
