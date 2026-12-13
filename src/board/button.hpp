#pragma once

#include <cstdint>

namespace board {

enum class Press { none, down, short_press, long_press };

class Button {
public:
    void begin(bool down, uint32_t now) {
        raw_ = stable_ = down;
        armed_ = !down;
        long_sent_ = false;
        changed_at_ = pressed_at_ = now;
    }

    Press poll(bool down, uint32_t now) {
        if (down != raw_) {
            raw_ = down;
            changed_at_ = now;
        }
        if (raw_ != stable_ && now - changed_at_ >= 30) {
            stable_ = raw_;
            if (stable_) {
                pressed_at_ = changed_at_;
                long_sent_ = false;
                if (armed_) return Press::down;
            } else {
                const bool short_press = armed_ && !long_sent_;
                armed_ = true;
                return short_press ? Press::short_press : Press::none;
            }
        }
        if (raw_ && stable_ && armed_ && !long_sent_ && now - pressed_at_ >= 2000) {
            long_sent_ = true;
            return Press::long_press;
        }
        return Press::none;
    }

    uint32_t held_ms(uint32_t now) const {
        return stable_ && armed_ && !long_sent_ ? now - pressed_at_ : 0;
    }

private:
    uint32_t changed_at_ = 0;
    uint32_t pressed_at_ = 0;
    bool raw_ = false;
    bool stable_ = false;
    bool armed_ = false;
    bool long_sent_ = false;
};

} // namespace board
