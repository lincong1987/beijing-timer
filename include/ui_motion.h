#pragma once

#include <cstdint>

namespace beijing_clock {

// Sample every control at the same instant, even on a slow paint.
struct MotionFrame {
    std::uint64_t now_ms;
    bool enabled;
    bool running{};
};

class Transition {
public:
    void reset(float value) {
        initialized_ = true;
        from_ = target_ = value;
        duration_ = 0;
    }

    float sample(MotionFrame& frame, float target, unsigned duration_ms) {
        if (!initialized_ || !frame.enabled || duration_ms == 0) {
            reset(target);
        } else if (target != target_) {
            // Reversing a switch mid-slide starts from its current position.
            from_ = value_at(frame.now_ms);
            target_ = target;
            start_ = frame.now_ms;
            duration_ = duration_ms;
        }
        const float value = value_at(frame.now_ms);
        frame.running |= value != target_;
        return value;
    }

private:
    float value_at(std::uint64_t now) const {
        const auto elapsed = now - start_;
        if (elapsed >= duration_) return target_;
        const float remaining = 1.0f - static_cast<float>(elapsed) / duration_;
        return target_ + (from_ - target_) * remaining * remaining * remaining;
    }

    std::uint64_t start_{};
    unsigned duration_{};
    float from_{};
    float target_{};
    bool initialized_{};
};

} // namespace beijing_clock
