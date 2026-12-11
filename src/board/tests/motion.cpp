#include "board/motion.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    constexpr double tau = 6.283185307179586;
    for (const double hz : {0.4, 0.8, 1.25}) {
        board::Motion filter;
        int left = 0;
        int right = 0;
        for (unsigned i = 0; i < 300; ++i) {
            const auto x = static_cast<float>(0.35 * std::sin(tau * hz * i * 0.02));
            const auto result = filter.update({x, 0, -std::sqrt(1 - x * x)}, 20);
            left = std::min(left, result.tilt_x);
            right = std::max(right, result.tilt_x);
            assert(result.motion < 50);
            assert(!result.face_down);
        }
        assert(left <= -29 && right >= 29);
    }

    board::Motion filter;
    filter.update({0, 0, -1}, 20);
    const auto moved = filter.update({0.6f, -0.5f, -0.625f}, 20);
    assert(moved.tilt_x >= 20 && moved.tilt_y >= 15);
    auto step = moved;
    for (int i = 0; i < 5; ++i) step = filter.update({0.6f, -0.5f, -0.625f}, 20);
    assert(step.tilt_x >= 55);

    filter.reset();
    filter.update({0, 0, -1}, 20);
    unsigned longest_shake = 0;
    unsigned shake_run = 0;
    for (unsigned i = 0; i < 50; ++i) {
        const auto x = static_cast<float>(1.3 * std::sin(tau * 5 * i * 0.02));
        const auto result = filter.update({x, 0, -1}, 20);
        shake_run = result.motion > 60 ? shake_run + 20 : 0;
        longest_shake = std::max(longest_shake, shake_run);
    }
    assert(longest_shake >= 300);

    filter.reset();
    filter.update({0, 0, -1}, 20);
    assert(filter.update({1.5f, 0, -1}, 20).motion > 60);
    for (int i = 0; i < 10; ++i) step = filter.update({0, 0, -1}, 20);
    assert(step.motion < 60);

    filter.reset();
    assert(!filter.update({0, 0, -1}, 20).face_down);
    board::MotionReading reading;
    for (int i = 0; i < 6; ++i) reading = filter.update({0, 0, 1}, 20);
    assert(reading.face_down);
    assert(!filter.update({0, 0, -1}, 20).face_down);
    filter.reset();
    reading = filter.update({0, 0, 1}, 20);
    assert(reading.face_down && reading.motion == 0);
    assert(!filter.update({0, 0, 1.5f}, 500).face_down);
    std::puts("Mouvement: bercement, reponse du tilt, secousse et retournement");
}
