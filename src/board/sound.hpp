#pragma once

#include "touig_sound.hpp"

namespace board {

class Synth {
public:
    bool start(touig::Sound sound) {
        sound_ = sound;
        index_ = 0;
        length_ = touig::sound_samples(sound);
        return active();
    }

    bool active() const { return index_ < length_; }

    int16_t next_sample() {
        return active() ? touig::sound_sample(sound_, index_++) / 4 : 0;
    }

private:
    touig::Sound sound_ = touig::Sound::none;
    uint32_t index_ = 0;
    uint32_t length_ = 0;
};

} // namespace board
