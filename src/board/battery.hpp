#pragma once

#include <cstdint>

namespace board {

// Waveshare 1.54 schematic: R27 = 200 kOhm, R32 = 100 kOhm.
// A low-voltage reminder under load, not a calibrated charge percentage.
class Battery {
public:
    void sample(uint32_t pin_mv) {
        millivolts = pin_mv * 3;
        const bool valid = millivolts >= 2000 && millivolts <= 4500;
        const bool crossing = low ? millivolts >= 3700 : millivolts <= 3550;
        if (!valid || !crossing) {
            consecutive = 0;
        } else if (++consecutive == 3) {
            low = !low;
            consecutive = 0;
        }
    }

    uint32_t millivolts = 0;
    bool low = false;

private:
    unsigned consecutive = 0;
};

} // namespace board
