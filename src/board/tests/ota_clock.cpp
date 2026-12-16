#include "board/ota_clock.hpp"
#include <cassert>

int main() {
    using namespace board;
    // 01:00 UTC, including the 2028 leap year. No further sync packets.
    constexpr uint32_t changes[]{1774746000, 1792890000, 1806195600,
                                 1824944400, 1837645200, 1856394000};
    companion::Zone zone{60, changes[0], 120};
    for (auto utc : changes) {
        const auto old = zone.minutes;
        assert(zone.transition == utc);
        assert(advance_zone(zone, utc - 1) == 0);
        const auto expected = old == 60 ? 3600 : -3600;
        assert(advance_zone(zone, utc) == expected);
        assert(zone.minutes == old + expected/60 && zone.transition > utc);
        assert(advance_zone(zone, utc) == 0);
    }
    auto missed = paris_at(changes[0] - 100);
    assert(advance_zone(missed, changes[4]+1) == 3600 && missed.transition == changes[5]);
    companion::Zone fixed{60,0,0};
    assert(!advance_zone(fixed, changes[1]) && fixed.minutes == 60);
    companion::Zone other{-300,changes[0]-86400,-240};
    assert(advance_zone(other, changes[0]) == 3600 && !other.transition);

    constexpr int64_t utc = changes[0]-4;
    constexpr int64_t local = utc+3600;
    const auto clock = OtaClock::capture(local, paris_at(utc));
    assert(!after_update(false, local, utc+8, clock)); // actual power loss
    assert(!after_update(true, 0, utc, {}));
    for (auto data : {clock, OtaClock{}}) {
        // Both the legacy and new paths can cross DST during installation.
        auto reboot = after_update(true, local, utc+8, data);
        assert(reboot && reboot->utc == utc+8 && reboot->zone.minutes == 60);
        assert(advance_zone(reboot->zone, reboot->utc) == 3600);
        assert(reboot->zone.minutes == 120 && reboot->zone.transition == changes[1]);
    }
    for (auto rtc : {int64_t(0), utc-1, utc+86400}) {
        auto reset = after_update(true, local, rtc, clock);
        assert(reset && reset->utc == utc && reset->zone.transition == changes[0]);
    }
    auto legacy = after_update(true,local,0,{});
    assert(legacy && legacy->utc + legacy->zone.minutes*60 == local);
    assert(legacy->zone.transition == changes[0]);
    auto summer = after_update(true, utc+86400+7200, 0, {});
    assert(summer && summer->zone.minutes == 120 && summer->zone.transition == changes[1]);
    auto distant = after_update(true,utc-12600,utc+7,clock); // ignore stale metadata
    assert(distant && distant->zone.minutes == -210 && distant->utc == utc+7);
    auto nepal = after_update(true,utc+20700,utc+7,{});
    assert(nepal && nepal->zone.minutes == 345 && nepal->utc == utc+7);
    auto fixed_restore = after_update(true,local,utc+9,OtaClock::capture(local, fixed));
    assert(fixed_restore && fixed_restore->zone.minutes == 60 && !fixed_restore->zone.transition);
}
