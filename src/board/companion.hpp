#pragma once

#include "touig.hpp"
#include <array>
#include <optional>

namespace board::companion {

// Little endian. Fits in a single write even with the default ATT MTU.
using Request = std::array<uint8_t, 15>;
using Report = std::array<uint8_t, 20>;
struct Zone {
    int16_t minutes;
    uint32_t transition;
    int16_t next_minutes;
};
struct Sync {
    uint32_t utc;
    Zone zone;
};

inline std::optional<Sync> decode(const Request& r, unsigned pin) {
    auto u16 = [&](int i) { return uint16_t(r[i] | (r[i+1] << 8)); };
    auto u32 = [&](int i) { return u16(i) | (uint32_t(u16(i+2)) << 16); };
    if (r[0] != 1 || !pin || u16(1) != pin) return {};
    Sync sync{u32(3), {int16_t(u16(7)), u32(9), int16_t(u16(13))}};
    // The Arduino 2.x system clock uses signed 32-bit seconds.
    if (sync.utc < 1735689600 || sync.utc > INT32_MAX ||
        (sync.zone.transition && (sync.zone.transition <= sync.utc || sync.zone.transition > INT32_MAX))) return {};
    for (auto offset : {sync.zone.minutes, sync.zone.next_minutes})
        if (offset < -720 || offset > 840) return {};
    return sync;
}

inline Report encode(touig::Dashboard d, uint16_t mv, bool low, uint32_t utc, int16_t offset) {
    Report r{1, 1, d.stage, uint8_t(d.muted | d.asleep<<1 | low<<2 | d.first_cuddle<<3 |
                                   d.hungry<<4 | d.thirsty<<5 | d.tired<<6)};
    auto put = [&](int i, uint16_t n) { r[i] = n; r[i+1] = n >> 8; };
    put(4,d.age_days); put(6,d.care_days); put(8,d.next_age); put(10,d.next_care);
    put(12,mv); put(14,utc); put(16,utc >> 16); put(18,offset);
    return r;
}

void open();
bool active();
std::optional<Sync> poll();
void publish(const Report& report);
void overlay(mousse::Frame& frame);
void close();

} // namespace board::companion
