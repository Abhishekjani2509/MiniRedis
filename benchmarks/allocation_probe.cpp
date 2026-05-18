#include "miniredis/database.hpp"
#include <cstdlib>
#include <iostream>
#include <new>
static std::size_t allocations=0;
void* operator new(std::size_t size) { ++allocations; if(auto p=std::malloc(size ? size : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
int main() {
    miniredis::Database db;
    std::string key(64,'k'), value(64,'v'); db.set(key,value);
    const auto before=allocations;
    std::size_t bytes=0;
    for(int i=0;i<10000;++i) bytes+=db.get(key)->size();
    std::cout << "{\"operations\":10000,\"allocations\":" << allocations-before << ",\"bytes_read\":" << bytes << "}\n";
}
