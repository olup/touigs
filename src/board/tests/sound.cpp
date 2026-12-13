#include "board/sound.hpp"

#include <cassert>
#include <cstdio>
#include <cstdlib>

int main() {
    using touig::Sound;
    board::Synth synth;
    assert(!synth.start(Sound::none));
    assert(synth.next_sample() == 0);

    for (auto sound : {Sound::peekaboo, Sound::munch, Sound::drop, Sound::laugh, Sound::pop,
                       Sound::hiccup, Sound::yawn, Sound::cheer, Sound::lullaby, Sound::branch, Sound::bloom,
                       Sound::bouquet, Sound::fruit, Sound::low, Sound::middle, Sound::high}) {
        assert(synth.start(sound));
        unsigned samples = 0;
        unsigned audible = 0;
        int previous = 0;
        while (synth.active()) {
            const auto pcm = synth.next_sample();
            assert(std::abs(pcm) <= 1500);
            assert(std::abs(pcm - previous) < 400);
            if (pcm != 0) ++audible;
            previous = pcm;
            ++samples;
        }
        assert(samples == touig::sound_samples(sound) && audible > 100);
        assert(std::abs(previous) < 100);
        assert(synth.next_sample() == 0);
    }
    std::puts("Audio: seize clips, amplitude douce et transitions bornees");
}
