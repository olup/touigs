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

    bool down() const { return stable_; }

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

namespace board {

// Defer PLUS to release so pressing it just before MINUS never opens the bag.
class SideButtons {
public:
    void begin(bool plus, bool minus, uint32_t now) {
        plus_.begin(plus, now);
        minus_.begin(minus, now);
        chord_ = fired_ = false;
    }

    struct Events { bool bag, mute, connect; uint32_t mute_progress; };
    Events poll(bool plus, bool minus, uint32_t now) {
        auto p = plus_.poll(plus, now);
        auto m = minus_.poll(minus, now);
        if (!chord_ && plus_.held_ms(now) && minus_.held_ms(now)) {
            chord_ = true;
            start_ = now;
        }
        if (chord_) {
            if (!plus || !minus) fired_ = true;
            const bool connect = !fired_ && now - start_ >= 3000;
            fired_ |= connect;
            if (!plus_.down() && !minus_.down()) chord_ = fired_ = false;
            return {false, false, connect, 0};
        }
        return {p == Press::short_press || p == Press::long_press, m == Press::long_press,
                false, minus_.held_ms(now)};
    }

private:
    Button plus_, minus_;
    bool chord_ = false, fired_ = false;
    uint32_t start_ = 0;
};

} // namespace board
