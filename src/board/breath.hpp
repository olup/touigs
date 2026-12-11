#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace board {

class Breath {
public:
    static constexpr unsigned sample_rate = 16'000;
    static constexpr unsigned window_samples = 1280;

    void push(int16_t pcm) {
        // Remove DC and very slow offset changes before measuring the spectrum.
        dc_ += 0.0156f * (pcm - dc_);
        const float sample = pcm - dc_;
        energy_ += sample * sample;

        // Hann window, calculated with one oscillator and no PCM history.
        const float weight = 0.5f - 0.5f * cosine_;
        const float next_cosine = 0.999987952f * cosine_ - 0.004908719f * sine_;
        sine_ = 0.004908719f * cosine_ + 0.999987952f * sine_;
        cosine_ = next_cosine;
        for (auto& bin : bins_) {
            const float next = weight * sample + bin.coefficient * bin.last - bin.previous;
            bin.previous = bin.last;
            bin.last = next;
        }
        if (++samples_ == window_samples) finish_window();
    }

    int level() const { return level_; }
    unsigned rms() const { return rms_; }

    void suppress() {
        clear_window();
        dc_ = 0;
        consecutive_ = 0;
        level_ = 0;
        rms_ = 0;
    }

private:
    struct Bin {
        float coefficient;
        float last = 0;
        float previous = 0;

        float power() const {
            return std::max(0.0f, last * last + previous * previous - coefficient * last * previous);
        }
    };

    void clear_window() {
        for (auto& bin : bins_) bin.last = bin.previous = 0;
        energy_ = 0;
        samples_ = 0;
        cosine_ = 1;
        sine_ = 0;
    }

    void finish_window() {
        float sum = 0;
        float peak = 0;
        std::array<float, bins_count> power{};
        for (unsigned i = 0; i < bins_.size(); ++i) {
            power[i] = bins_[i].power();
            sum += power[i];
            peak = std::max(peak, power[i]);
        }
        const auto occupied = std::count_if(power.begin(), power.end(), [sum](float value) {
            return value > sum / (bins_count * 6);
        });

        const float low = sum * (16.0f / (3.0f * window_samples * window_samples));
        const float total = energy_ / window_samples;
        rms_ = static_cast<unsigned>(std::sqrt(total));
        const bool broadband = occupied >= 9 && peak < sum * 0.33f;
        const bool strong = low > total * 0.22f && low > std::max(3600.0f, floor_ * 9.0f);
        const bool wind = broadband && strong && !periodic(power, sum);

        if (calibration_ < 5) {
            ++calibration_;
            floor_ += (low - floor_) / calibration_;
        } else if (wind) {
            consecutive_ = std::min(consecutive_ + 1, 2U);
        } else {
            consecutive_ = 0;
            const float rate = low < floor_ ? 0.03f : 0.004f;
            // Keep individual transients from raising the noise floor.
            floor_ += rate * (std::min(low, floor_ * 4 + 144) - floor_);
        }
        const float reference = std::max(400.0f, floor_);
        level_ = consecutive_ == 2 ? static_cast<int>(std::clamp(
            56.0f + (low / reference - 9.0f) * 2.0f, 56.0f, 100.0f)) : 0;
        clear_window();
    }

    static constexpr unsigned bins_count = 21;

    static bool periodic(const std::array<float, bins_count>& power, float sum) {
        // The inverse transform of band power estimates periodic correlation.
        // Look for a strong pitch period without retaining any sample history.
        constexpr float tau = 6.28318530718f;
        for (unsigned half_ms = 8; half_ms <= 34; ++half_ms) {
            const float step = tau * 12.5f * half_ms / 2000;
            const float coefficient = 2 * std::cos(step);
            float previous = std::cos(3 * step);
            float current = std::cos(4 * step);
            float correlation = 0;
            for (float band : power) {
                correlation += band * current;
                const float next = coefficient * current - previous;
                previous = current;
                current = next;
            }
            if (correlation > sum * 0.58f) return true;
        }
        return false;
    }

    // 2*cos(2*pi*f/sample_rate), f = 50, 62.5, ..., 300 Hz.
    std::array<Bin, bins_count> bins_{{
        {1.999614481f}, {1.999397637f}, {1.999132617f}, {1.998819426f}, {1.998458072f},
        {1.998048565f}, {1.997590912f}, {1.997085127f}, {1.996531220f}, {1.995929206f},
        {1.995279098f}, {1.994580913f}, {1.993834667f}, {1.993040379f}, {1.992198067f},
        {1.991307751f}, {1.990369453f}, {1.989383197f}, {1.988349004f}, {1.987266901f},
        {1.986136914f},
    }};
    float energy_ = 0;
    float dc_ = 0;
    float floor_ = 144;
    float cosine_ = 1;
    float sine_ = 0;
    unsigned samples_ = 0;
    unsigned calibration_ = 0;
    unsigned consecutive_ = 0;
    int level_ = 0;
    unsigned rms_ = 0;
};

} // namespace board
