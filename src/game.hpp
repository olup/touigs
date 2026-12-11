#pragma once

#include <array>
#include <cstdint>

namespace mousse {

constexpr int size = 80;
constexpr uint32_t idle_ms = 60'000;
constexpr uint32_t face_down_dodo_ms = 30'000;
constexpr uint32_t face_down_power_ms = 60'000;
using Frame = std::array<uint16_t, size * size>;
constexpr unsigned legacy_save_size = 4;
constexpr unsigned max_need = 3;
constexpr uint32_t phase_ms = 90'000;
using Snapshot = std::array<uint8_t, 28>;

enum class Need { hunger, thirst, play, rest, count };
enum class Stage { baby, young, adult };

struct PetStatus {
    std::array<uint8_t, static_cast<unsigned>(Need::count)> needs;
    Stage stage;
    bool night;
};

struct Point {
    int x;
    int y;
};

struct Input {
    Point tap{-1, -1};
    int tilt_x = 0;
    int tilt_y = 0;
    bool blanket = false;
    bool power = false;
    bool blow = false;
    bool shake = false;
    bool moved = false;
    bool next_phase = false;
    bool face_down = false;
};

struct Effects {
    bool redraw = false;
    bool save = false;
    bool sleep = false;
};

class Game {
public:
    void wake(uint32_t now, Snapshot saved = {});
    Effects update(uint32_t now, const Input& input = {});
    Snapshot snapshot() const;
    PetStatus status() const;
    bool tucked() const { return tucked_; }
    uint32_t face_down_ms() const;
    void draw(Frame& frame) const;

private:
    void advance_world(uint32_t elapsed);
    void set_tucked(bool tucked);
    void tend(Need need, unsigned amount = 1);
    void pose(const Input& input);
    void roll(const Input& input);

    uint32_t last_activity_ = 0;
    uint32_t last_step_ = 0;
    uint32_t last_update_ = 0;
    uint32_t flipped_at_ = 0;
    uint32_t pond_time_ = 0;
    uint32_t resting_ms_ = 0;
    std::array<uint8_t, static_cast<unsigned>(Need::count)> needs_{{1, 1, 1, 0}};
    unsigned growth_ = 0;
    unsigned blink_tick_ = 0;
    unsigned delight_ = 0;
    unsigned flowers_ = 0;
    unsigned breeze_ = 0;
    unsigned shake_ = 0;
    unsigned sip_ = 0;
    int lean_x_ = 0;
    int lean_y_ = 0;
    bool tucked_ = false;
    bool face_down_ = false;
    bool berry_ = false;
    bool asleep_ = false;
    bool redraw_ = true;
    bool save_ = false;
    int berry_x_ = 18 * 16;
    int berry_y_ = 56 * 16;
    int speed_x_ = 0;
    int speed_y_ = 0;
};

} // namespace mousse
