#pragma once
#include <chrono>
#include <cstdint>
namespace miniredis {
class IClock { public: virtual ~IClock()=default; virtual int64_t nowMs() const=0; };
class SteadyClock final : public IClock {
public: int64_t nowMs() const override { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
};
}
