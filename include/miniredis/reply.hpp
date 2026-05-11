#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace miniredis {
struct Reply {
    enum class Kind { Simple, Error, Bulk, NullBulk, Integer, Array } kind;
    std::string text;
    int64_t integer = 0;
    std::vector<Reply> elements;
    static Reply simple(std::string s) { return {Kind::Simple, std::move(s), 0, {}}; }
    static Reply error(std::string s) { return {Kind::Error, std::move(s), 0, {}}; }
    static Reply bulk(std::string s) { return {Kind::Bulk, std::move(s), 0, {}}; }
    static Reply null() { return {Kind::NullBulk, {}, 0, {}}; }
    static Reply number(int64_t n) { return {Kind::Integer, {}, n, {}}; }
    static Reply array(std::vector<Reply> a) { return {Kind::Array, {}, 0, std::move(a)}; }
};
}
