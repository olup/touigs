#pragma once

#include "companion.hpp"

namespace board {

// EU clock changes occur at 01:00 UTC on the last Sundays of March and
// October. The board and BLE protocol support 2025 through January 2038.
inline companion::Zone paris_at(int64_t utc) {
    constexpr int64_t day = 86400;
    int year = 2025;
    int64_t jan = 1735689600 / day;
    while (year < 2038 && utc / day >= jan + 365 + (year % 4 == 0)) {
        jan += 365 + (year % 4 == 0);
        ++year;
    }
    const auto last_sunday = [](int64_t end) {
        return (end - (end + 4) % 7) * day + 3600;
    };
    const auto leap = year % 4 == 0;
    const auto march = last_sunday(jan + 89 + leap);     // March 31
    const auto october = last_sunday(jan + 303 + leap); // October 31
    if (utc < march) return {60, uint32_t(march), 120};
    if (utc < october) return {120, uint32_t(october), 60};
    const auto next_jan = jan + 365 + leap;
    const auto next_march = last_sunday(next_jan + 89 + ((year + 1) % 4 == 0));
    return {60, uint32_t(next_march), 120};
}

// Only repeat the rule if both offsets and the exact instant match the
// phone's prediction. A fixed UTC+1 zone must never inherit Paris DST.
inline int advance_zone(companion::Zone& zone, int64_t utc) {
    if (!zone.transition || utc < zone.transition) return 0;
    const auto before = zone.minutes;
    const auto expected = paris_at(int64_t(zone.transition) - 1);
    if (zone.minutes == expected.minutes && zone.next_minutes == expected.next_minutes &&
        zone.transition == expected.transition) {
        zone = paris_at(utc); // Also handles months asleep and multiple changes.
    } else {
        zone = {zone.next_minutes, 0, 0};
    }
    return (zone.minutes - before) * 60;
}

} // namespace board
