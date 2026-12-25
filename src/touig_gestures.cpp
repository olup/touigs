#include "touig_model.hpp"

#include <algorithm>
#include <cstdlib>

namespace touig::detail {
namespace {

constexpr int fixed = 256;
constexpr unsigned entry_quiet = 300;
constexpr unsigned idle_quiet = 1'500;

int distance(Point a, Point b) {
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

} // namespace

void Gestures::center() {
    neutral_ = quiet_mean_;
    calibrating_ = false;
    old_x_ = old_y_ = 0;
    reset_rocking();
}

void Gestures::reset_rocking() {
    rock_at_.reset();
    rocks_ = 0;
    rock_side_ = 0;
}

// The child may already be rocking when the blanket is selected. Measure
// travel from each turning point without waiting for a level or still pose.
void Gestures::rock_blanket(Tick t, int x, Signals& out) {
    auto& b = blanket_;
    if (b.direction && t - b.at > 2'000) b = {x};
    const int travel = x - b.peak;
    if (b.direction * travel > 0) {
        b.peak = x;
    } else if (std::abs(travel) >= (b.direction ? 20 : 10)) {
        // Follow even fast reversals so shaking cannot count as a slower sway.
        if (b.direction && t - b.at >= 220) {
            ++b.changes;
            out.rock = true;
        } else {
            b.changes = 0;
        }
        b.direction = travel > 0 ? 1 : -1;
        b.peak = x;
        b.at = t;
    }
    out.rocks = b.changes;
}

void Gestures::begin_activity() {
    if (quiet_ms_ >= entry_quiet) {
        center();
    } else {
        calibrating_ = true;
        old_x_ = old_y_ = 0;
        reset_rocking();
    }
}

Signals Gestures::sample(Tick t, unsigned dt, const Senses& s, Context context, bool touching_body) {
    Signals out;
    const Point pose{std::clamp(s.tilt_x, -100, 100) * fixed, std::clamp(s.tilt_y, -100, 100) * fixed};
    const bool locked = context != Context::idle;
    if (locked_ && !locked) quiet_ms_ = 0;
    locked_ = locked;
    if (s.face_down || s.motion >= 12) {
        quiet_ms_ = 0;
    } else {
        if (!quiet_ms_ || distance(pose, quiet_start_) > 5 * fixed || distance(pose, quiet_mean_) > 5 * fixed) {
            quiet_start_ = quiet_mean_ = pose;
            quiet_ms_ = 0;
        }
        const auto previous = quiet_ms_;
        quiet_ms_ = std::min(quiet_ms_ + dt, idle_quiet);
        const int weight = static_cast<int>(std::min(dt, entry_quiet));
        const int window = static_cast<int>(std::min(quiet_ms_, entry_quiet));
        if (window) {
            quiet_mean_.x += (pose.x - quiet_mean_.x) * weight / window;
            quiet_mean_.y += (pose.y - quiet_mean_.y) * weight / window;
        }
        if ((calibrating_ && quiet_ms_ >= entry_quiet) ||
            (!locked && previous < idle_quiet && quiet_ms_ >= idle_quiet)) center();
    }
    out.tilt_ready = !calibrating_;
    if (out.tilt_ready && !s.face_down) {
        out.x = std::clamp((pose.x - neutral_.x) / fixed, -100, 100);
        out.y = std::clamp((pose.y - neutral_.y) / fixed, -100, 100);
    }
    const bool deliberate_tilt = std::max(std::abs(out.x), std::abs(out.y)) >= 15;
    if (std::abs(out.x - old_x_) >= 8 || std::abs(out.y - old_y_) >= 8) {
        out.moving = true;
        out.activity = deliberate_tilt;
        old_x_ = out.x;
        old_y_ = out.y;
    }

    if (s.face_down) {
        if (!hide_at_) {
            hide_at_ = t;
            out.activity = true;
        }
        if (!tucked_ && t - *hide_at_ >= 30'000) {
            out.long_hide = tucked_ = true;
        }
    } else if (hide_at_) {
        out.long_hide = !tucked_ && t - *hide_at_ > 30'000;
        hide_at_.reset();
        tucked_ = false;
    }

    if (!s.face_down && s.motion > 60) {
        if (!shake_at_) shake_at_ = t;
        if (!shaking_ && t - *shake_at_ >= 300) out.shake = shaking_ = true;
        if (!dizzy_ && t - *shake_at_ >= 2'500) out.dizzy = dizzy_ = true;
        out.activity |= shaking_;
    } else {
        shake_at_.reset();
        shaking_ = dizzy_ = false;
    }
    if (!s.face_down && s.breath > 55) {
        if (!blow_at_) blow_at_ = t;
        if (!blowing_ && t - *blow_at_ >= 200) out.blow = blowing_ = true;
    } else {
        blow_at_.reset();
        blowing_ = false;
    }

    if (context == Context::blanket) {
        reset_rocking();
        if (s.face_down || shaking_) blanket_ = {s.tilt_x};
        else rock_blanket(t, s.tilt_x, out);
    } else {
        blanket_ = {s.tilt_x};
        const int side = out.x >= 15 && out.x <= 60 ? 1 : out.x <= -15 && out.x >= -60 ? -1 : 0;
        if (context == Context::activity || s.face_down || s.motion >= 50 ||
            std::abs(out.x) > 60 || (rock_at_ && t - *rock_at_ > 1'250)) {
            reset_rocking();
        } else if (side && side != rock_side_) {
            if (rock_at_ && t - *rock_at_ >= 400) {
                ++rocks_;
                out.rock = true;
            } else {
                rocks_ = 0;
            }
            rock_at_ = t;
            rock_side_ = side;
        }
        out.rocks = rocks_;
    }

    const auto finger = s.face_down ? std::nullopt : s.finger;
    if (finger && !finger_) {
        out.press = true;
        out.to = start_ = previous_ = *finger;
        finger_at_ = stroke_at_ = t;
        stroke_origin_ = touching_body ? finger : std::nullopt;
        stroke_direction_ = 0;
        furthest_ = 0;
        body_ = touching_body;
        moved_ = caressed_ = false;
    }
    if (finger && finger_) {
        const int displacement = distance(*finger, start_);
        moved_ |= displacement >= 5;
        if (displacement >= furthest_) {
            furthest_ = displacement;
            previous_ = *finger;
        }
        // Start measuring on entry. The next sample can already be on the pot.
        if (stroke_origin_ && finger->y != finger_->y) {
            const int dy = finger->y - stroke_origin_->y;
            const int dx = std::abs(finger->x - stroke_origin_->x);
            const int threshold = t - stroke_at_ >= 200 ? 5 : 8;
            if (stroke_direction_ * dy > 0) {
                // Follow the furthest point until a real return stroke.
                stroke_origin_ = finger;
            } else if (std::abs(dy) >= std::max(threshold, dx)) {
                out.stroke = caressed_ = true;
                stroke_direction_ = dy > 0 ? 1 : -1;
                stroke_origin_ = finger;
                stroke_at_ = t;
                taps_ = 0;
            }
        }
        if (!touching_body) {
            stroke_origin_.reset();
        } else if (!stroke_origin_) {
            stroke_origin_ = finger;
            stroke_at_ = t;
        }
    }
    if (!finger && finger_) {
        out.release = !s.face_down;
        out.from = start_;
        out.to = previous_;
        out.tap = out.release && !caressed_ && !moved_ && t - finger_at_ <= 350;
        if (out.tap && body_) {
            if (!taps_ || t - first_tap_ > 1'500) {
                taps_ = 0;
                first_tap_ = finger_at_;
            }
            if (++taps_ == 4) {
                taps_ = 0;
                out.tickle = true;
            }
        }
    }
    finger_ = finger;
    out.activity |= out.press || out.release || out.stroke || out.blow || out.rock ||
                    s.bag || s.mute || s.rest;
    return out;
}

} // namespace touig::detail
