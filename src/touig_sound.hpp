#pragma once

#include "touig.hpp"
#include <algorithm>

namespace touig {

constexpr unsigned sound_rate = 16'000;

namespace sound_detail {
struct Note {
    uint16_t hz;
    uint16_t ms;
    uint8_t level;
};

inline constexpr Note peekaboo[]{{392, 90, 67}, {523, 90, 77}, {659, 140, 70}};
inline constexpr Note munch[]{{196, 60, 85}, {0, 30, 0}, {147, 80, 68}};
inline constexpr Note drop[]{{740, 56, 55}, {494, 103, 47}};
inline constexpr Note laugh[]{{349, 102, 74}, {0, 30, 0}, {440, 96, 67}, {330, 116, 53}};
inline constexpr Note pop[]{{560, 24, 70}, {233, 85, 77}};
inline constexpr Note hiccup[]{{208, 43, 62}, {370, 102, 64}};
inline constexpr Note yawn[]{{294, 120, 53}, {262, 170, 52}, {165, 230, 41}};
inline constexpr Note cheer[]{{392, 105, 66}, {494, 105, 71}, {587, 110, 75}, {784, 210, 65}};
inline constexpr Note lullaby[]{{330, 260, 54}, {392, 230, 50}, {440, 310, 52}, {392, 220, 48},
                              {294, 280, 50}, {330, 225, 47}, {262, 275, 46}, {220, 470, 43}};

inline constexpr Note growth[]{{330, 130, 48}, {494, 155, 60}, {659, 180, 51}, {740, 175, 46}, {988, 280, 40}};

inline constexpr Note keys[]{{392, 260, 55}, {494, 260, 55}, {587, 260, 55}};

struct Score {
    const Note* notes;
    unsigned count;
};

template <unsigned Count>
constexpr Score score(const Note (&notes)[Count]) { return {notes, Count}; }

constexpr Score score(Sound sound) {
    switch (sound) {
        case Sound::peekaboo: return score(peekaboo);
        case Sound::munch: return score(munch);
        case Sound::drop: return score(drop);
        case Sound::laugh: return score(laugh);
        case Sound::pop: return score(pop);
        case Sound::hiccup: return score(hiccup);
        case Sound::yawn: return score(yawn);
        case Sound::cheer: return score(cheer);
        case Sound::lullaby: return score(lullaby);
        case Sound::branch: return {growth, 2};
        case Sound::bloom: return {growth, 3};
        case Sound::bouquet: return {growth, 4};
        case Sound::fruit: return score(growth);
        case Sound::low: return {keys, 1};
        case Sound::middle: return {keys + 1, 1};
        case Sound::high: return {keys + 2, 1};
        case Sound::none: return {nullptr, 0};
    }
    return {nullptr, 0};
}

} // namespace sound_detail

constexpr uint32_t sound_samples(Sound sound) {
    const auto score = sound_detail::score(sound);
    uint32_t count = 0;
    for (unsigned i = 0; i < score.count; ++i) count += score.notes[i].ms * (sound_rate / 1'000);
    return count;
}

// Sample by index so the card and SDL can synthesize in buffers of any size.
constexpr int16_t sound_sample(Sound sound, uint32_t index) {
    const auto score = sound_detail::score(sound);
    for (unsigned i = 0; i < score.count; ++i) {
        const auto note = score.notes[i];
        const uint32_t length = note.ms * (sound_rate / 1'000);
        if (index >= length) {
            index -= length;
            continue;
        }
        const int phase = static_cast<int>((index * note.hz * 32 / sound_rate) % 32);
        const int wave = (phase < 16 ? phase : 32 - phase) * 2 - 16;
        const int envelope = static_cast<int>(std::min({index * 64 / 192, (length - index) * 64 / 600, 64u}));
        return static_cast<int16_t>(wave * envelope * note.level / 16);
    }
    return 0;
}

} // namespace touig
