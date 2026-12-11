#pragma once

#include "panda.hpp"

namespace mousse::panda {

constexpr unsigned demo_frames_per_clip = 30;
constexpr Clip demo_clips[] = {Clip::idle, Clip::eat, Clip::dance, Clip::sleepy, Clip::grumpy};
constexpr unsigned demo_frames = demo_frames_per_clip * std::size(demo_clips);

struct DemoPose {
    Clip clip;
    unsigned index;
    Point tilt;
};

inline DemoPose demo_pose(unsigned frame) {
    const unsigned index = frame % demo_frames_per_clip;
    const auto clip = demo_clips[(frame % demo_frames) / demo_frames_per_clip];
    const int horizontal = 8 * (8 - std::abs(static_cast<int>(index) - 15));
    return {clip, index, {horizontal, 0}};
}

} // namespace mousse::panda
