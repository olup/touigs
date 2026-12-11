#include "board/breath.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>

namespace {

constexpr double tau = 6.283185307179586;
constexpr unsigned sample_rate = board::Breath::sample_rate;

class Noise {
public:
    double next() {
        seed_ = seed_ * 1664525u + 1013904223u;
        return (seed_ >> 8) / 8388608.0 - 1.0;
    }

private:
    uint32_t seed_ = 7321;
};

template<typename Signal>
unsigned longest_blow(Signal signal, unsigned ms = 1000) {
    board::Breath breath;
    Noise noise;
    for (unsigned i = 0; i < sample_rate / 2; ++i) breath.push(20 * noise.next());

    unsigned longest = 0;
    unsigned current = 0;
    for (unsigned i = 0; i < ms * 16; ++i) {
        const double t = static_cast<double>(i) / sample_rate;
        breath.push(static_cast<int16_t>(signal(t, noise) + 20 * noise.next()));
        current = breath.level() > 55 ? current + 1 : 0;
        longest = std::max(longest, current);
    }
    return longest / 16;
}

double blowing(double t, Noise& noise) {
    double sum = 0;
    for (unsigned j = 0; j < 17; ++j) {
        const double f = 62.0 + 13.65 * j;
        sum += std::sin(tau * (f * t + j * j * 0.073));
    }
    return 650 * sum + 280 * noise.next();
}

} // namespace

int main() {
    const auto wind_ms = longest_blow(blowing);
    assert(wind_ms >= 500);
    assert(longest_blow([](double, Noise&) { return 0; }) == 0);
    assert(longest_blow([](double, Noise& noise) { return 1600 * noise.next(); }) < 200);
    assert(longest_blow([](double t, Noise&) {
        return 4200 * std::sin(tau * 103 * t) + 1200 * std::sin(tau * 206 * t) +
            900 * std::sin(tau * 309 * t);
    }) < 200);
    assert(longest_blow([](double t, Noise& noise) {
        const auto phase = tau * (123 * t + 28 * t * t);
        const auto envelope = 0.6 + 0.4 * std::sin(tau * 4 * t);
        return envelope * (5300 * std::sin(phase) + 2300 * std::sin(phase * 2) +
            1300 * std::sin(phase * 3) + 300 * noise.next());
    }) < 200);
    for (double hz : {65.0, 80.0, 90.0}) {
        assert(longest_blow([hz](double t, Noise& noise) {
            const auto phase = tau * (hz * t + 0.4 * std::sin(tau * 2 * t));
            return 5000 * std::sin(phase) + 3600 * std::sin(2 * phase) +
                2600 * std::sin(3 * phase) + 1800 * std::sin(4 * phase) + 160 * noise.next();
        }) < 200);
    }

    double low1 = 0;
    double low2 = 0;
    double dc = 0;
    assert(longest_blow([&](double, Noise& noise) {
        low1 += 0.1 * (noise.next() - low1);
        low2 += 0.12 * (low1 - low2);
        dc += 0.035 * (low2 - dc);
        return 17'000 * (low2 - dc);
    }) >= 500);

    assert(longest_blow([](double t, Noise& noise) {
        return t < 0.05 ? std::exp(-t * 95) * (28000 * noise.next() + 4000 * std::sin(tau * 120 * t)) : 0;
    }) < 200);
    assert(longest_blow([](double t, Noise& noise) {
        return t < 0.13 ? blowing(t, noise) : 0;
    }) < 200);

    board::Breath breath;
    Noise noise;
    for (unsigned i = 0; i < sample_rate / 2; ++i) breath.push(20 * noise.next());
    for (unsigned i = 0; i < sample_rate / 2; ++i) breath.push(blowing(double(i) / sample_rate, noise));
    assert(breath.level() > 55 && breath.rms() > 60);
    breath.suppress();
    assert(breath.level() == 0 && breath.rms() == 0);
    for (unsigned i = 0; i < board::Breath::window_samples; ++i) {
        breath.push(blowing(double(i) / sample_rate, noise));
    }
    assert(breath.level() == 0);

    board::Breath noisy_room;
    for (unsigned i = 0; i < sample_rate * 2; ++i) {
        noisy_room.push(blowing(double(i) / sample_rate, noise) / 2);
        assert(noisy_room.level() <= 55);
    }
    for (unsigned i = 0; i < sample_rate / 2; ++i) {
        noisy_room.push(blowing(double(i) / sample_rate, noise) * 2);
    }
    assert(noisy_room.level() > 55);
    std::printf("Souffle: %u ms detectes, voix, bruit et transitoires rejetes\n", wind_ms);
}
