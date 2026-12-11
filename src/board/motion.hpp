#pragma once

#include <algorithm>
#include <cmath>

namespace board {

struct Acceleration {
    float x;
    float y;
    float z;

    Acceleration operator-(Acceleration other) const {
        return {x - other.x, y - other.y, z - other.z};
    }

    float magnitude_squared() const {
        return x * x + y * y + z * z;
    }

    void follow(Acceleration sample, float weight) {
        x += (sample.x - x) * weight;
        y += (sample.y - y) * weight;
        z += (sample.z - z) * weight;
    }
};

struct MotionReading {
    int tilt_x = 0;
    int tilt_y = 0;
    int motion = 0;
    bool face_down = false;
};

class Motion {
public:
    // The sample is in g, with X towards the right edge, Y towards the top,
    // and Z pointing out of the back. The normal interval is 20 ms.
    MotionReading update(Acceleration sample, float elapsed_ms) {
        if (!initialized_ || elapsed_ms > 160) {
            tilt_ = gravity_ = sample;
            envelope_ = 0;
            initialized_ = true;
        } else {
            // At 50 Hz these weights are equivalent to about 4.3 and 0.63 Hz.
            tilt_.follow(sample, weight(elapsed_ms, 29));
            gravity_.follow(sample, weight(elapsed_ms, 245));
        }
        const float movement = std::sqrt((sample - gravity_).magnitude_squared());
        // Bridge the zero crossings of a shake without adding delay to
        // its onset. A single spike decays before the game's 300 ms gate.
        envelope_ = std::max(movement, envelope_ * (1 - weight(elapsed_ms, 120)));
        return {
            percent(tilt_.x), percent(-tilt_.y),
            std::clamp(static_cast<int>(envelope_ * 100), 0, 100),
            tilt_.z >= 0.75f && tilt_.z <= 1.25f &&
                std::abs(tilt_.x) < 0.4f && std::abs(tilt_.y) < 0.4f
        };
    }

    void reset() { initialized_ = false; }

private:
    static float weight(float elapsed, float time_constant) {
        // Backward Euler keeps the filter stable when a read arrives late.
        return elapsed / (elapsed + time_constant);
    }

    static int percent(float value) {
        return std::clamp(static_cast<int>(std::round(value * 100)), -100, 100);
    }

    Acceleration tilt_{};
    Acceleration gravity_{};
    float envelope_ = 0;
    bool initialized_ = false;
};

} // namespace board
