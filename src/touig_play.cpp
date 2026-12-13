#include "touig_model.hpp"

#include <algorithm>
#include <cstdlib>

namespace touig::detail {

// Three wide touch lanes. Mousse plays the whole phrase before handing it over.
// A mistake repeats that phrase without losing the shorter ones already learned.
void Session::melody(const Signals& input) {
    auto& a = data_.activity;
    const auto age = tick() - a.phase_at;
    constexpr Sound tones[]{Sound::low, Sound::middle, Sound::high};
    enum { ready, listen, answer, retry, success };
    const auto start = [&](uint8_t phase) {
        a.phase = phase;
        a.phase_at = tick();
        response_.redraw = true;
    };
    if (a.phase == answer) {
        if (input.press) {
            const int key = lane_at(input.to.x);
            if (key != a.notes[a.step]) {
                start(retry);
                react(Mood::laugh, Sound::laugh);
            } else {
                if (!a.step) visit_day();
                ++a.step;
                start(a.step == a.length ? success : answer);
                react(Mood::smile, tones[key]);
            }
        } else if (age >= 8'000) {
            start(ready);
        }
        return;
    }
    if (a.phase == success) {
        if (age < 680) return;
        if (a.length == last_phrase(data_.growth)) {
            finish_game();
            return;
        }
        ++a.length;
        start(ready);
        react(Mood::cheer, Sound::pop);
        return;
    }
    if (a.phase == listen) {
        if (age < 870) return;
        if (++a.step == a.length) {
            a.step = 0;
            start(answer);
            react(Mood::glance);
            return;
        }
    } else {
        if (age < (a.phase == retry ? 1200u : 720u)) return;
        a.step = 0;
    }
    start(listen);
    react(Mood::hum, tones[a.notes[a.step]]);
}

// Hide, animate one adjacent swap at a time, then wait for a choice.
// The crossing is visual only: the bug changes lanes at the end of the move.
void Session::ladybug(const Signals& input) {
    auto& a = data_.activity;
    const auto age = tick() - a.phase_at;
    enum { show, shuffle, choose, empty, found };
    switch (a.phase) {
        case show:
            if (age < 1800) return;
            a.phase = shuffle;
            break;
        case shuffle:
            if (age < swap_ms(a.rematch)) return;
            if (a.lane == a.pair) ++a.lane;
            else if (a.lane == a.pair + 1) --a.lane;
            if (++a.step == swaps(a.rematch)) a.phase = choose;
            else a.pair = a.step == 1 ? 1 - a.pair : random() % 2;
            react(Mood::glance, Sound::drop);
            break;
        case choose:
            if (!input.press) return;
            a.pair = lane_at(input.to.x);
            if (a.lane == a.pair) {
                a.phase = found;
                react(Mood::smile, Sound::pop);
            } else {
                a.phase = empty;
                react(Mood::laugh, Sound::laugh);
            }
            break;
        case empty:
            if (age < 920) return;
            a.phase = choose;
            break;
        case found:
            if (age >= 1250) finish_game();
            return;
    }
    a.phase_at = tick();
    response_.redraw = true;
}

void Session::next_fruit() {
    auto& a = data_.activity;
    // At most one distractor between useful drops. A rematch asks for
    // two berries and one golden fruit, in either order.
    const bool need_gold = a.rematch && !a.golden;
    const bool need_red = a.step - a.golden < (a.rematch ? 2 : 3);
    const bool distractor = !a.phase && random() % 3 == 0;
    if (need_gold && need_red) a.falling_gold = random() % 2;
    else a.falling_gold = need_gold != distractor;
    a.phase = a.falling_gold ? !need_gold : !need_red;
    a.phase_at = tick();
}

void Session::harvest(const Signals& input) {
    auto& a = data_.activity;
    // Returning to level parks the basket between the trees to skip a fruit.
    if (input.tilt_ready) a.x = std::clamp(40 + input.x * 2, 14, 66);
    if (tick() - a.phase_at < fall_ms(a.rematch)) return;
    if (std::abs(a.x - lane_x(a.lane)) <= 12) {
        if (a.phase) {
            react(Mood::laugh, Sound::laugh);
        } else {
            // Only a catch changes sides, so a held tilt cannot win.
            a.lane = 2 - a.lane;
            ++a.step;
            if (a.falling_gold) ++a.golden;
            if (a.step == 3) {
                finish_game();
                return;
            }
            visit_day();
            react(Mood::smile, Sound::munch);
        }
    }
    next_fruit();
}

} // namespace touig::detail
