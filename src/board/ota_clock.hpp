#pragma once

#include "calendar.hpp"

namespace board {

// Separate from the game save. Only read on a verified OTA trial boot.
// Fixed-width little-endian fields on the ESP32, with no struct padding.
struct OtaClock {
    uint32_t local;
    uint32_t transition;
    int16_t minutes;
    int16_t next_minutes;

    static OtaClock capture(uint32_t local, companion::Zone zone) {
        return {local, zone.transition, zone.minutes, zone.next_minutes};
    }
};
static_assert(sizeof(OtaClock) == 12);

bool store_ota_clock(const OtaClock& clock);
OtaClock load_ota_clock();

inline std::optional<companion::Sync> after_update(bool software_reset, int64_t local,
                                                   int64_t rtc, OtaClock saved) {
    // All OTA transfers require a successful phone sync first.
    if (!software_reset || local < 1735689600 - 720*60 || local > int64_t(INT32_MAX) + 840*60) return {};
    constexpr int tolerance = 120; // Seconds from checkpoint to boot.
    companion::Zone zone{};
    if (saved.local == local) {
        if (saved.minutes < -720 || saved.minutes > 840 ||
            saved.next_minutes < -720 || saved.next_minutes > 840) return {};
        zone = {saved.minutes, saved.transition, saved.next_minutes};
    } else {
        // 0.1.0 and 0.1.1 saved only local time. Reconstruct the quarter-hour
        // offset from the running RTC, allowing for time spent flashing.
        const auto delta = local - rtc;
        const auto offset = (delta + (delta >= 0 ? 450 : -450)) / 900 * 15;
        if (rtc >= 1735689600 && rtc <= INT32_MAX && offset >= -720 && offset <= 840 &&
            rtc + offset*60 >= local && rtc + offset*60 <= local + tolerance) {
            zone.minutes = int16_t(offset);
            const auto paris = paris_at(local - offset*60);
            if (paris.minutes == offset) zone = paris;
        } else {
            // Legacy firmware sent no zone. Preserve its displayed time and
            // use Rennes until the next sync if the RTC cannot tell us more.
            zone = paris_at(local - 3600);
            if (zone.minutes != 60) zone = paris_at(local - 7200);
        }
    }
    const auto checkpoint = local - zone.minutes*60;
    if (checkpoint < 1735689600 || checkpoint > INT32_MAX) return {};
    const auto utc = rtc >= checkpoint && rtc <= checkpoint + tolerance && rtc <= INT32_MAX ? rtc : checkpoint;
    return companion::Sync{uint32_t(utc), zone};
}

} // namespace board
