#include "miniredis/database.hpp"
namespace miniredis {
void Database::set(std::string key, std::string value) {
    store_.insert_or_assign(std::move(key), Entry{std::move(value), std::nullopt});
}
std::optional<std::string> Database::get(std::string_view key) {
    auto it = store_.find(std::string(key));
    if (it == store_.end()) return std::nullopt;
    return it->second.value;
}
int64_t Database::del(std::span<const std::string> keys) {
    int64_t count = 0;
    for (const auto& key : keys) count += store_.erase(key);
    return count;
}
int64_t Database::exists(std::span<const std::string> keys) {
    int64_t count = 0;
    for (const auto& key : keys) count += store_.contains(key);
    return count;
}
}
