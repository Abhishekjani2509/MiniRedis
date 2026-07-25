// Isolated allocation/timing probe; compile without sanitizers for comparisons.
#include "miniredis/database.hpp"
#include "miniredis/resp_parser.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

static std::size_t allocations=0;
void* operator new(std::size_t size) {
    ++allocations;
    if (auto p=std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

std::string frame(const std::vector<std::string>& args) {
    std::string out="*"+std::to_string(args.size())+"\r\n";
    for (const auto& arg:args) out+="$"+std::to_string(arg.size())+"\r\n"+arg+"\r\n";
    return out;
}
template<class Work> void measure(const char* name, int repetition, int operations, Work work) {
    const auto before=allocations;
    const auto start=std::chrono::steady_clock::now();
    std::size_t checksum=0;
    for (int i=0;i<operations;++i) checksum+=work();
    const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    const auto count=allocations-before;
    std::cout << "{\"workload\":\"" << name << "\",\"repetition\":" << repetition
              << ",\"operations\":" << operations << ",\"elapsed_ns\":" << elapsed
              << ",\"allocations\":" << count << ",\"checksum\":" << checksum << "}\n";
}
int main() {
    const std::string key(64,'k'), value(64,'v');
    const auto complete=frame({"SET",key,value});
    std::vector<std::string> args{"MSET"};
    for (int i=0;i<8;++i) { args.push_back(std::to_string(i)); args.emplace_back(1024,'v'); }
    args.push_back("last"); args.emplace_back(1024,'z');
    const auto fragmented=frame(args);
    miniredis::RespParser parser;
    for (int rep=1;rep<=7;++rep) {
        miniredis::Database db; db.set(key,value);
        measure("set_overwrite",rep,200000,[&] { return db.set(key,value); });
        measure("get",rep,200000,[&] { return db.get(key)->size(); });
        measure("parse_complete",rep,100000,[&] {
            auto result=parser.parse(complete);
            return std::get<miniredis::Complete>(result).bytes_consumed;
        });
        measure("parse_fragmented",rep,1000,[&] {
            std::size_t count=0;
            for (std::size_t end=fragmented.size()-1024;end<fragmented.size();end+=16) {
                auto result=parser.parse(std::string_view(fragmented).substr(0,end));
                if (!std::holds_alternative<miniredis::NeedMoreData>(result)) throw std::runtime_error("unexpected prefix result");
                ++count;
            }
            return count+std::get<miniredis::Complete>(parser.parse(fragmented)).bytes_consumed;
        });
    }
}
