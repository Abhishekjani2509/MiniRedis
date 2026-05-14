#include "miniredis/database.hpp"
#include "miniredis/integer.hpp"
#include <limits>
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
std::expected<int64_t, std::string> Database::incrBy(std::string_view key, int64_t delta) {
    auto it = store_.find(std::string(key));
    int64_t old = 0;
    if (it != store_.end()) {
        auto value = parseInteger(it->second.value);
        if (!value) return std::unexpected("ERR value is not an integer or out of range");
        old = *value;
    }
    if ((delta > 0 && old > std::numeric_limits<int64_t>::max()-delta) ||
        (delta < 0 && old < std::numeric_limits<int64_t>::min()-delta))
        return std::unexpected("ERR increment or decrement would overflow");
    int64_t result = old + delta;
    if (it == store_.end()) set(std::string(key), std::to_string(result));
    else it->second.value = std::to_string(result);
    return result;
}

}
