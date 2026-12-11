#include "game.hpp"

#include <algorithm>
#include <cstdlib>

namespace mousse {
namespace {

constexpr uint32_t frame_ms = 100;
constexpr unsigned breeze_ticks = 12;
constexpr unsigned shake_ticks = 9;
constexpr Point mouth{43, 48};
constexpr Point fruit{67, 68};
constexpr uint8_t save_version = 2;
constexpr unsigned max_growth = 8;
constexpr unsigned sip_ticks = 9;
constexpr uint32_t rest_interval_ms = 15'000;
constexpr Point water{13, 65};

uint8_t checksum(const Snapshot& saved) {
    uint8_t crc = 0xa7;
    for (unsigned i = 0; i + 1 < saved.size(); ++i) {
        crc ^= saved[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : crc << 1;
        }
    }
    return crc;
}

constexpr unsigned index(Need need) {
    return static_cast<unsigned>(need);
}

bool near(Point point, Point center, int radius) {
    const int dx = point.x - center.x;
    const int dy = point.y - center.y;
    return dx * dx + dy * dy <= radius * radius;
}

struct Palette {
    uint16_t mist;
    uint16_t pale;
    uint16_t moss;
    uint16_t reed;
    uint16_t ink;
};

constexpr uint16_t rgb565(unsigned color) {
    return ((color >> 8) & 0xf800) | ((color >> 5) & 0x07e0) | ((color >> 3) & 0x001f);
}

constexpr Palette day{0xdeba, 0xc657, 0xa535, 0x7470, 0x42ca};
constexpr Palette night{rgb565(0x232844), rgb565(0x8999af), rgb565(0x556e8a),
                        rgb565(0x394f6a), rgb565(0x182338)};

struct Painter {
    Frame& pixels;
    const Palette& palette;

    void dot(int x, int y, uint16_t color) {
        if (x >= 0 && x < size && y >= 0 && y < size) {
            pixels[y * size + x] = color;
        }
    }

    void bar(int x, int y, int width, uint16_t color) {
        for (int i = 0; i < width; ++i) dot(x + i, y, color);
    }

    void oval(int x, int y, int rx, int ry, uint16_t color) {
        const int ax = rx * rx;
        const int ay = ry * ry;
        for (int dy = -ry; dy <= ry; ++dy) {
            for (int dx = -rx; dx <= rx; ++dx) {
                if (dx * dx * ay + dy * dy * ax <= ax * ay) dot(x + dx, y + dy, color);
            }
        }
    }

    void sprig(int x, int y, int height) {
        for (int i = 0; i < height; ++i) dot(x, y - i, palette.reed);
        bar(x - 2, y - height + 1, 2, palette.reed);
        bar(x + 1, y - height + 3, 2, palette.reed);
    }

    void flower(int x, int y) {
        sprig(x, y, 4);
        oval(x, y - 5, 2, 2, palette.pale);
        dot(x, y - 5, palette.ink);
    }

    void berry(int x, int y) {
        oval(x, y, 3, 3, palette.ink);
        oval(x, y, 2, 2, palette.reed);
        dot(x - 1, y - 1, palette.pale);
        dot(x, y - 3, palette.reed);
        dot(x + 1, y - 4, palette.ink);
    }
};

} // namespace

void Game::wake(uint32_t now, Snapshot saved) {
    *this = Game{};
    const auto legacy_sum = static_cast<uint8_t>(0xa7 + 13 + saved[1] * 31 + saved[2] * 47);
    if (saved[0] == 1 && saved[1] <= 3 && saved[2] <= 1 && saved[3] == legacy_sum) {
        flowers_ = saved[1];
        tucked_ = saved[2] != 0;
        growth_ = flowers_;
    } else if (saved[0] == save_version && saved.back() == checksum(saved)) {
        flowers_ = std::min<unsigned>(saved[1], 3);
        tucked_ = (saved[2] & 1) != 0;
        berry_ = !tucked_ && (saved[2] & 2) != 0;
        growth_ = std::min<unsigned>(saved[3], max_growth);
        for (unsigned i = 0; i < 4; ++i) pond_time_ |= uint32_t{saved[4 + i]} << (8 * i);
        pond_time_ %= 2 * phase_ms;
        for (unsigned i = 0; i < needs_.size(); ++i) needs_[i] = std::min<unsigned>(saved[8 + i], max_need);
        berry_x_ = std::clamp(saved[12] | (saved[13] << 8), 8 * 16, 71 * 16);
        berry_y_ = std::clamp(saved[14] | (saved[15] << 8), 26 * 16, 61 * 16);
        speed_x_ = std::clamp(int{saved[16]} - 36, -36, 36);
        speed_y_ = std::clamp(int{saved[17]} - 36, -36, 36);
        delight_ = std::min<unsigned>(saved[18], 12);
        breeze_ = std::min<unsigned>(saved[19], breeze_ticks);
        shake_ = std::min<unsigned>(saved[20], shake_ticks);
        sip_ = std::min<unsigned>(saved[21], sip_ticks);
        blink_tick_ = saved[22] % 50;
        lean_x_ = std::clamp(int{saved[23]} - 7, -7, 7);
        lean_y_ = std::clamp(int{saved[24]} - 4, -4, 4);
        resting_ms_ = (saved[25] | (saved[26] << 8)) % rest_interval_ms;
    }
    last_activity_ = last_step_ = last_update_ = now;
}

Snapshot Game::snapshot() const {
    Snapshot saved{};
    saved[0] = save_version;
    saved[1] = flowers_;
    saved[2] = (tucked_ ? 1 : 0) | (berry_ ? 2 : 0);
    saved[3] = growth_;
    for (unsigned i = 0; i < 4; ++i) saved[4 + i] = pond_time_ >> (8 * i);
    std::copy(needs_.begin(), needs_.end(), saved.begin() + 8);
    saved[12] = berry_x_ & 0xff;
    saved[13] = berry_x_ >> 8;
    saved[14] = berry_y_ & 0xff;
    saved[15] = berry_y_ >> 8;
    saved[16] = speed_x_ + 36;
    saved[17] = speed_y_ + 36;
    saved[18] = delight_;
    saved[19] = breeze_;
    saved[20] = shake_;
    saved[21] = sip_;
    saved[22] = blink_tick_;
    saved[23] = lean_x_ + 7;
    saved[24] = lean_y_ + 4;
    saved[25] = resting_ms_ & 0xff;
    saved[26] = resting_ms_ >> 8;
    saved.back() = checksum(saved);
    return saved;
}

PetStatus Game::status() const {
    const Stage stage = growth_ >= 7 ? Stage::adult : growth_ >= 3 ? Stage::young : Stage::baby;
    return {needs_, stage, pond_time_ >= phase_ms};
}

void Game::tend(Need need, unsigned amount) {
    auto& value = needs_[index(need)];
    const unsigned relief = std::min<unsigned>(value, amount);
    if (relief == 0) return;
    value -= relief;
    growth_ = std::min(growth_ + relief, max_growth);
    redraw_ = save_ = true;
}

void Game::advance_world(uint32_t elapsed) {
    const bool was_night = pond_time_ >= phase_ms;
    auto ticks = [this, elapsed](uint32_t interval) {
        return (pond_time_ % interval + elapsed) / interval;
    };
    auto increase = [this](Need need, uint32_t amount) {
        auto& current = needs_[index(need)];
        const auto next = std::min<unsigned>(current + amount, max_need);
        if (next != current) redraw_ = save_ = true;
        current = next;
    };
    // These intervals divide the day and night lengths, so a phase preview preserves the need timers.
    increase(Need::hunger, ticks(45'000));
    increase(Need::thirst, ticks(30'000));
    increase(Need::play, ticks(30'000));
    if (tucked_) {
        resting_ms_ += elapsed;
        tend(Need::rest, resting_ms_ / rest_interval_ms);
        resting_ms_ %= rest_interval_ms;
    } else {
        increase(Need::rest, ticks(45'000));
    }
    pond_time_ = (pond_time_ + elapsed) % (2 * phase_ms);
    if (was_night != (pond_time_ >= phase_ms)) redraw_ = save_ = true;
}

uint32_t Game::face_down_ms() const {
    return face_down_ ? std::min(last_update_ - flipped_at_, face_down_power_ms) : 0;
}

void Game::set_tucked(bool tucked) {
    tucked_ = tucked;
    resting_ms_ = 0;
    berry_ = false;
    delight_ = 0;
    lean_x_ = lean_y_ = 0;
    redraw_ = save_ = true;
}

Effects Game::update(uint32_t now, const Input& input) {
    if (asleep_) return {};
    // Count only the time before the automatic cutoff, even after a long gap.
    const uint32_t remaining = idle_ms - (last_update_ - last_activity_);
    uint32_t elapsed = std::min(now - last_update_, remaining);
    if (face_down_) {
        const uint32_t previous = face_down_ms();
        elapsed = std::min(elapsed, face_down_power_ms - previous);
        if (previous < face_down_dodo_ms && previous + elapsed >= face_down_dodo_ms) {
            const uint32_t until_dodo = face_down_dodo_ms - previous;
            advance_world(until_dodo);
            if (!tucked_) set_tucked(true);
            elapsed -= until_dodo;
        }
    }
    advance_world(elapsed);
    last_update_ = now;
    if (input.power || now - last_activity_ >= idle_ms || face_down_ms() >= face_down_power_ms) {
        asleep_ = true;
        return {false, true, true};
    }
    if (input.face_down != face_down_) {
        face_down_ = input.face_down;
        flipped_at_ = now;
        last_activity_ = now;
    }
    if (input.moved || input.blow || input.shake || input.next_phase) last_activity_ = now;
    if (input.next_phase) {
        pond_time_ = (pond_time_ + phase_ms) % (2 * phase_ms);
        redraw_ = save_ = true;
    }

    if (input.blanket && !face_down_) {
        last_activity_ = now;
        set_tucked(!tucked_);
    }

    if (!face_down_ && input.tap.x >= 0 && input.tap.x < size &&
        input.tap.y >= 0 && input.tap.y < size) {
        last_activity_ = now;
        if (near(input.tap, fruit, 9) && !tucked_ && !berry_) {
            berry_ = true;
            berry_x_ = 18 * 16;
            berry_y_ = 56 * 16;
            speed_x_ = speed_y_ = 0;
        } else if (near(input.tap, water, 7) && !tucked_) {
            tend(Need::thirst);
            sip_ = sip_ticks;
        } else if (near(input.tap, {41 + lean_x_, 43 + lean_y_}, 17 + 2 * static_cast<int>(status().stage))) {
            if (tucked_) set_tucked(false);
            delight_ = 12;
            tend(Need::play);
        }
        redraw_ = true;
    }

    if (input.blow) {
        breeze_ = breeze_ticks;
        if (!tucked_) tend(Need::play);
        redraw_ = true;
    }
    if (input.shake) {
        shake_ = shake_ticks;
        if (!tucked_) tend(Need::play);
        redraw_ = true;
    }

    const uint32_t elapsed_steps = (now - last_step_) / frame_ms;
    last_step_ += elapsed_steps * frame_ms;
    for (uint32_t i = 0; i < std::min(elapsed_steps, uint32_t{5}); ++i) {
        const bool blinking = blink_tick_ == 49;
        blink_tick_ = (blink_tick_ + 1) % 50;
        if (!tucked_ && (blinking || blink_tick_ == 49)) redraw_ = true;

        if (delight_) {
            --delight_;
            redraw_ = true;
        }
        if (breeze_) {
            --breeze_;
            redraw_ = true;
        }
        if (shake_) {
            --shake_;
            redraw_ = true;
        }
        if (sip_) {
            --sip_;
            redraw_ = true;
        }
        if (!face_down_) {
            pose(input);
            if (berry_) roll(input);
        }
    }

    const Effects effects{redraw_, save_, false};
    redraw_ = save_ = false;
    return effects;
}

void Game::pose(const Input& input) {
    if (tucked_) return;
    const int x = std::clamp(input.tilt_x, -100, 100) / 14;
    const int y = std::clamp(input.tilt_y, -100, 100) / 23;
    const int next_x = lean_x_ + std::clamp(x - lean_x_, -2, 2);
    const int next_y = lean_y_ + std::clamp(y - lean_y_, -2, 2);
    redraw_ |= next_x != lean_x_ || next_y != lean_y_;
    lean_x_ = next_x;
    lean_y_ = next_y;
}

void Game::roll(const Input& input) {
    auto speed = [](int previous, int tilt) {
        tilt = std::clamp(tilt, -100, 100);
        if (std::abs(tilt) < 10) tilt = 0;
        return std::clamp(previous * 3 / 4 + tilt / 5, -36, 36);
    };

    const Point before{berry_x_ / 16, berry_y_ / 16};
    speed_x_ = speed(speed_x_, input.tilt_x);
    speed_y_ = speed(speed_y_, input.tilt_y);
    berry_x_ = std::clamp(berry_x_ + speed_x_, 8 * 16, 71 * 16);
    berry_y_ = std::clamp(berry_y_ + speed_y_, 26 * 16, 61 * 16);
    if (berry_x_ == 8 * 16 || berry_x_ == 71 * 16) speed_x_ = 0;
    if (berry_y_ == 26 * 16 || berry_y_ == 61 * 16) speed_y_ = 0;

    const Point after{berry_x_ / 16, berry_y_ / 16};
    if (before.x != after.x || before.y != after.y) redraw_ = true;
    if (near(after, {mouth.x + lean_x_, mouth.y + lean_y_}, 8)) {
        berry_ = false;
        delight_ = 12;
        tend(Need::hunger);
        redraw_ = true;
        if (flowers_ < 3) {
            ++flowers_;
            save_ = true;
        }
    }
}

void Game::draw(Frame& frame) const {
    const auto state = status();
    const auto& palette = state.night ? night : day;
    const auto& [mist, pale, moss, reed, ink] = palette;
    Painter p{frame, palette};
    frame.fill(mist);
    for (int y = 50; y < size; ++y) p.bar(0, y, size, state.night ? reed : pale);
    p.oval(40, 54, 35, 18, moss);
    p.oval(40, 53, 33, 17, pale);
    p.oval(40, 51, 30, 14, moss);
    p.bar(12, 49, 8, pale);
    p.bar(55, 39, 7, pale);
    p.bar(57, 55, 10, pale);
    p.bar(29, 65, 15, pale);
    p.bar(47, 63, 5, pale);
    if (state.night) {
        p.oval(12, 13, 5, 5, pale);
        p.oval(14, 11, 4, 4, mist);
        p.dot(26, 13, pale);
        p.dot(36, 19, pale);
        p.dot(47, 8, pale);
        p.dot(59, 15, pale);
        p.dot(70, 9, pale);
        p.dot(65, 24, pale);
    } else {
        p.oval(12, 12, 4, 4, pale);
        p.oval(12, 12, 3, 3, mist);
    }

    p.sprig(9, 43, 8);
    p.sprig(13, 43, 5);
    p.sprig(68, 46, 7);
    p.sprig(73, 47, 10);
    const int foreground = -lean_x_ / 3;
    p.sprig(5 + foreground, 72, 7);
    p.sprig(17 + foreground, 74, 5);
    if (flowers_ > 0) p.flower(21, 33);
    if (flowers_ > 1) p.flower(62, 33);
    if (flowers_ > 2) p.flower(24, 72);

    if (breeze_) {
        const int distance = (breeze_ticks - breeze_) * 4;
        p.bar(3 + distance, 26, 13, reed);
        p.bar(5 + distance, 27, 8, reed);
        p.bar(10 + distance, 31, 11, reed);
        p.bar(5 + distance, 60, 10, pale);
    }
    if (shake_) {
        const int spread = (shake_ticks - shake_) * 2;
        p.bar(20 - spread / 2, 60 + spread / 3, 10, pale);
        p.bar(51 + spread / 2, 60 + spread / 3, 11, pale);
        p.bar(28 - spread / 2, 64 + spread / 3, 8, reed);
        p.bar(49 + spread / 2, 64 + spread / 3, 8, reed);
    }

    const int hop = !tucked_ && shake_ ? (shake_ % 3) * 2 : 0;
    const int bob = delight_ > 6 && (delight_ / 2) % 2 == 0 ? -1 : 0;
    const int x = 41 + lean_x_;
    const int y = 43 + lean_y_ + bob - hop;
    const int grown = static_cast<int>(state.stage);
    const int eyes = 7 + grown;
    const int eye_y = y - 3 - grown;
    const bool slipping = std::abs(lean_x_) >= 4 || std::abs(lean_y_) >= 3;
    p.oval(x, 56 + lean_y_, 17 + grown, 4, reed);
    p.oval(x, y + 3, 15 + 2 * grown, 11 + grown, ink);
    p.oval(x - eyes, eye_y - 2, 6 + grown, 6 + grown, ink);
    p.oval(x + eyes, eye_y - 2, 6 + grown, 6 + grown, ink);
    p.oval(x, y + 3, 14 + 2 * grown, 10 + grown, moss);
    p.oval(x - eyes, eye_y - 2, 5 + grown, 5 + grown, moss);
    p.oval(x + eyes, eye_y - 2, 5 + grown, 5 + grown, moss);
    p.oval(x, y + 7, 10 + grown, 5 + grown, pale);
    p.oval(x - eyes - 2, y + 2, 2, 1, pale);
    p.oval(x + eyes + 2, y + 2, 2, 1, pale);
    if (grown) {
        p.dot(x - eyes - 3, y + 4, reed);
        p.dot(x + eyes + 3, y + 4, reed);
    }
    if (grown == 2) {
        p.dot(x - 2, y - 3, pale);
        p.dot(x, y - 4, pale);
        p.dot(x + 2, y - 3, pale);
    }

    if (tucked_ || delight_ || breeze_ || sip_ || blink_tick_ == 49) {
        p.bar(x - eyes - 1, eye_y, 3, ink);
        p.bar(x + eyes - 1, eye_y, 3, ink);
    } else {
        const int glance = slipping ? std::clamp(lean_x_, -1, 1) : 0;
        p.oval(x - eyes + glance, eye_y, 1, 2, ink);
        p.oval(x + eyes + glance, eye_y, 1, 2, ink);
    }

    if (slipping || hop || sip_) {
        p.oval(x, y + 4, 2, 2, ink);
        p.dot(x, y + 4, pale);
        if (!sip_) {
            p.oval(x - 15 - grown, y + 3, 3, 2, reed);
            p.oval(x + 15 + grown, y + 2, 3, 2, reed);
        }
    } else {
        p.bar(x - 1, y + 4, 3, ink);
        if (!tucked_) {
            p.dot(x - 2, y + 3, ink);
            p.dot(x + 2, y + 3, ink);
        }
    }

    if (tucked_) {
        p.oval(41, 54, 16 + 2 * grown, 7 + grown, ink);
        p.oval(41, 54, 15 + 2 * grown, 6 + grown, reed);
        p.bar(30, 51, 14, moss);
        p.bar(36, 53, 16, moss);
        p.bar(34, 20, 5, reed);
        p.dot(37, 21, reed);
        p.dot(36, 22, reed);
        p.bar(34, 23, 5, reed);
        p.bar(42, 16, 4, moss);
        p.dot(44, 17, moss);
        p.bar(42, 18, 4, moss);
    } else if (delight_ && !slipping) {
        const int lift = (12 - delight_) / 3;
        const auto heart = state.night ? pale : ink;
        p.bar(38, 22 - lift, 2, heart);
        p.bar(41, 22 - lift, 2, heart);
        p.bar(38, 23 - lift, 5, heart);
        p.bar(39, 24 - lift, 3, heart);
        p.dot(40, 25 - lift, heart);
    }

    if (!tucked_) {
        p.oval(water.x, water.y, 6, 6, reed);
        p.oval(water.x, water.y, 5, 5, pale);
        p.dot(water.x, water.y - 3, ink);
        p.bar(water.x - 1, water.y - 2, 3, ink);
        p.oval(water.x, water.y + 1, 2, 2, ink);
        p.dot(water.x - 1, water.y, pale);
    }
    if (sip_) {
        const int lift = (sip_ticks - sip_) / 2;
        p.oval(x - 14, y - lift, 2, 2, reed);
        p.dot(x - 14, y - lift, pale);
        p.dot(x - 17, y + 3 - lift, pale);
    }

    if (berry_) {
        p.berry(berry_x_ / 16, berry_y_ / 16);
    } else if (!tucked_) {
        p.oval(fruit.x, fruit.y, 7, 6, reed);
        p.oval(fruit.x, fruit.y, 6, 5, state.night ? pale : mist);
        p.berry(fruit.x, fruit.y);
    }
}

} // namespace mousse
