#pragma once
#include "miniredis/clock.hpp"
#include <map>
#include <memory>
#include <expected>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
namespace miniredis {
struct StringHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view key) const noexcept { return std::hash<std::string_view>{}(key); }
};
using ExpiryIndex = std::multimap<int64_t, std::string>;
struct Entry {
    std::string value;
    std::optional<ExpiryIndex::iterator> expiry;
};
class Database {
public:
    explicit Database(std::shared_ptr<IClock> clock = std::make_shared<SteadyClock>(), std::size_t max_keys = 100000) : clock_(std::move(clock)), max_keys_(max_keys) {}
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = delete;
    Database& operator=(Database&&) = delete;
    bool canSetPairs(std::span<const std::string> pairs);
    bool set(std::string key, std::string value);
    std::optional<std::string> get(std::string_view key);
    int64_t del(std::span<const std::string> keys);
    int64_t exists(std::span<const std::string> keys);
    std::expected<int64_t, std::string> incrBy(std::string_view key, int64_t delta);
    std::expected<bool, std::string> expire(std::string_view key, int64_t seconds);
    int64_t ttlSeconds(std::string_view key);
    bool persist(std::string_view key);
    std::size_t expireSome(std::size_t budget);
    std::size_t expiryRecords() const { return expiry_.size(); }
    uint64_t expiredCount() const { return expired_count_; }
    void clear();
    std::size_t size();
private:
    using Store = std::unordered_map<std::string, Entry, StringHash, std::equal_to<>>;
    Store::iterator findLive(std::string_view key);
    void erase(Store::iterator it);
    Store store_;
    ExpiryIndex expiry_;
    std::shared_ptr<IClock> clock_;
    std::size_t max_keys_;
    uint64_t expired_count_=0;
};
}
