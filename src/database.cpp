#include "miniredis/database.hpp"
#include "miniredis/integer.hpp"
#include <limits>
#include <unordered_set>
namespace miniredis {
bool Database::set(std::string key, std::string value) {
    auto it=findLive(key);
    if (it==store_.end() && store_.size()>=max_keys_) return false;
    if (it!=store_.end()) {
        if (it->second.expiry) expiry_.erase(*it->second.expiry);
        it->second.expiry.reset();
        it->second.value=std::move(value);
    } else {
        store_.emplace(std::move(key), Entry{std::move(value), std::nullopt});
    }
    return true;
}
std::optional<std::string> Database::get(std::string_view key) {
    auto it = findLive(key);
    if (it == store_.end()) return std::nullopt;
    return it->second.value;
}
int64_t Database::del(std::span<const std::string> keys) {
    int64_t count = 0;
    for (const auto& key : keys) { auto it=findLive(key); if(it!=store_.end()) { erase(it); ++count; } }
    return count;
}
int64_t Database::exists(std::span<const std::string> keys) {
    int64_t count = 0;
    for (const auto& key : keys) count += findLive(key)!=store_.end();
    return count;
}
std::expected<int64_t, std::string> Database::incrBy(std::string_view key, int64_t delta) {
    auto it = findLive(key);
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
    if (it == store_.end()) { if(!set(std::string(key), std::to_string(result))) return std::unexpected("ERR database key limit reached"); }
    else it->second.value = std::to_string(result);
    return result;
}

Database::Store::iterator Database::findLive(std::string_view key) {
    auto it=store_.find(key);
    if(it!=store_.end() && it->second.expiry && (*it->second.expiry)->first<=clock_->nowMs()) {
        erase(it); ++expired_count_; return store_.end();
    }
    return it;
}
void Database::erase(Store::iterator it) {
    if(it->second.expiry) expiry_.erase(*it->second.expiry);
    store_.erase(it);
}
std::expected<bool, std::string> Database::expire(std::string_view key, int64_t seconds) {
    const auto now=clock_->nowMs();
    if(seconds<std::numeric_limits<int64_t>::min()/1000 ||
       (seconds>0 && seconds>(std::numeric_limits<int64_t>::max()-now)/1000))
        return std::unexpected("ERR invalid expire time in 'expire' command");
    auto it=findLive(key); if(it==store_.end()) return false;
    if(seconds<=0) { erase(it); return true; }
    if(it->second.expiry) expiry_.erase(*it->second.expiry);
    it->second.expiry=expiry_.emplace(now+seconds*1000,it->first);
    return true;
}
int64_t Database::ttlSeconds(std::string_view key) {
    auto it=findLive(key); if(it==store_.end()) return -2;
    if(!it->second.expiry) return -1;
    auto remaining=(*it->second.expiry)->first-clock_->nowMs();
    // Redis rounds TTL to the nearest second, not down.
    if(remaining<0) remaining=0;
    return remaining/1000 + (remaining%1000>=500 ? 1 : 0);
}
bool Database::persist(std::string_view key) {
    auto it=findLive(key); if(it==store_.end() || !it->second.expiry) return false;
    expiry_.erase(*it->second.expiry); it->second.expiry.reset(); return true;
}
std::size_t Database::expireSome(std::size_t budget) {
    const auto now=clock_->nowMs(); std::size_t count=0;
    while(count<budget && !expiry_.empty() && expiry_.begin()->first<=now) {
        auto it=store_.find(expiry_.begin()->second);
        erase(it); ++count; ++expired_count_;
    }
    return count;
}
std::size_t Database::size() {
    // Exact DBSIZE is an explicit O(e log n) exception to bounded maintenance.
    expireSome(store_.size()); return store_.size();
}
void Database::clear() { store_.clear(); expiry_.clear(); }

bool Database::canSetPairs(std::span<const std::string> pairs) {
    std::unordered_set<std::string_view> additions;
    for(std::size_t i=0;i<pairs.size();i+=2) if(findLive(pairs[i])==store_.end()) additions.insert(pairs[i]);
    return additions.size()<=max_keys_-store_.size();
}

}
