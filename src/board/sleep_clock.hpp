#pragma once

#include "companion.hpp"

namespace board {

// Only a real deep sleep preserves this snapshot. No flash writes, no
// assumption about elapsed time across a power loss or a new firmware.
struct SleepClock {
    int64_t utc;
    companion::Zone zone;

    std::optional<int64_t> resume(bool deep_sleep, int64_t rtc) const {
        if (!deep_sleep || utc <= 0) return {};
        // A stopped or reset time source must not move Mousse backwards.
        return rtc >= utc ? rtc : utc;
    }
};

} // namespace board
