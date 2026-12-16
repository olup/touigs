#include "board/sleep_clock.hpp"
#include <cassert>
int main() {
    constexpr int64_t t = 1797435207;
    const board::SleepClock empty{};
    assert(!empty.resume(true,t));
    const board::SleepClock saved{t,{60,1800000000,120}};
    assert(!saved.resume(false,t+12)); // Power loss or flash.
    assert(saved.resume(true,t+12) == t+12);
    assert(saved.resume(true,t+3600) == t+3600);
    assert(saved.resume(true,0) == t);
    assert(saved.resume(true,t-1) == t);
    assert(*saved.resume(true,t+42)+saved.zone.minutes*60 == t+3642);
}
