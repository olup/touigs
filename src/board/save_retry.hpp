#pragma once

#include <cstdint>

namespace board {

class SaveRetry {
public:
    static constexpr unsigned max_failures = 5;

    explicit SaveRetry(bool writable = true) : writable_(writable) {}

    void request(uint32_t now) {
        if (!writable_ || pending()) return;
        failures_ = 0;
        next_attempt_ = now;
        dirty_ = true;
    }

    bool pending() const { return dirty_ && failures_ < max_failures; }

    bool due(uint32_t now) const {
        return pending() && static_cast<int32_t>(now - next_attempt_) >= 0;
    }

    void complete(uint32_t now, bool success) {
        if (success) {
            dirty_ = false;
            failures_ = 0;
        } else {
            ++failures_;
            next_attempt_ = now + (250U << (failures_ - 1));
        }
    }

    unsigned failures() const { return failures_; }

private:
    bool writable_;
    bool dirty_ = false;
    unsigned failures_ = 0;
    uint32_t next_attempt_ = 0;
};

} // namespace board
