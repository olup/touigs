#pragma once

// The contract between the cactus game and whatever runs it.
// The Mac simulator and the Waveshare firmware only fill Senses and obey Response.

#include "game.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace touig {

using mousse::Frame;
using mousse::Point;

struct Clock {
    uint32_t ms = 0;                // Monotonic since this start. Wraps after 49 days.
    std::optional<int64_t> local;   // Local wall time in seconds since 1970. Empty when the time is unknown.
    uint32_t build_day = 0;          // Fallback calendar day since 1970, never used to age the pet.
    int32_t offset_change = 0;     // Local offset delta in seconds, once per clock change.
};

struct Dashboard {
    uint16_t age_days, care_days, next_age, next_care;
    uint8_t stage;
    bool muted, asleep, first_cuddle, hungry, thirsty, tired;
};

struct Senses {
    std::optional<Point> finger;    // Finger on the screen, in 80 x 80 pixels.
    int tilt_x = 0;                 // Gravity, -100 to 100. Positive when the right edge points down.
    int tilt_y = 0;                 // Gravity, -100 to 100. Positive when the bottom edge points down.
    int motion = 0;                 // 0 to 100. Acceleration without gravity.
    int breath = 0;                 // 0 to 100. Stays 0 without a microphone.
    bool face_down = false;
    bool companion = false;  // A parent is using the dashboard.
    bool synchronize = false; // Correct the wall clock without ageing the pet.
    bool bag = false;               // PLUS was just pressed.
    bool mute = false;              // MINUS was just held.
    unsigned mute_progress = 0;     // Time held in milliseconds, capped at 2000.
    bool rest = false;              // PWR was just pressed.
};

enum class Sound : uint8_t { none, peekaboo, munch, drop, laugh, pop, hiccup, yawn, cheer, lullaby, branch, bloom, bouquet, fruit, low, middle, high };

struct Response {
    bool redraw = false;
    bool save = false;
    bool sleep = false;             // Save, turn the screen off and sleep. The game stays idle until a new World.
    Sound sound = Sound::none;      // Already none when muted.
    std::optional<int64_t> set_clock; // The child placed the sun. Keep this as the new local time.
};

using Save = std::vector<uint8_t>;

class World {
public:
    explicit World(Clock now, const Save& saved = {});
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // False when the bytes are damaged or come from an unknown version. Empty bytes start a new cactus.
    static bool readable(const Save& saved);
    static std::optional<int64_t> saved_local(const Save& saved);

    // Call at least every 20 ms. Never blocks or allocates after the constructor.
    Response update(Clock now, const Senses& senses);
    const Frame& draw(bool low_battery = false);
    Save save() const;
    Dashboard dashboard() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace touig
