#pragma once

#include "game.hpp"

#include <cstdint>
#include <optional>

namespace board {

class Touch {
public:
    static constexpr int scale = 3;

    // CST816 registers 0x01 through 0x06, read after TP_INT.
    void packet(const uint8_t (&data)[6], uint32_t now) {
        constexpr int lcd_size = mousse::size * scale;
        if (data[1] == 0 || (data[2] >> 6) == 1) {
            finger_.reset();
            return;
        }

        const int x = ((data[2] & 0x0f) << 8) | data[3];
        const int y = ((data[4] & 0x0f) << 8) | data[5];
        if (x < lcd_size && y < lcd_size) {
            finger_ = mousse::Point{x / scale, y / scale};
            last_touch_ = now;
        }
    }

    std::optional<mousse::Point> finger(uint32_t now) {
        if (now - last_touch_ >= 120) finger_.reset();
        return finger_;
    }

private:
    std::optional<mousse::Point> finger_;
    uint32_t last_touch_ = 0;
};

} // namespace board
