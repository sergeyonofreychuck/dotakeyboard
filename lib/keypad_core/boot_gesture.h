// Boot pairing-reset gesture: FR-08 (data-model.md §7, research R11).
// Both buttons held from the first tick for PAIRING_RESET_HOLD_MS clears all bonds.
#pragma once

#include "debouncer.h"
#include "interfaces.h"

namespace kp {

class BootGesture {
public:
    enum class State : uint8_t { Armed, Holding, Fired, Aborted };

    explicit BootGesture(Ms holdMs) : hold_(holdMs) {}

    // First tick: both buttons' first (stable) samples.
    void onBoot(bool btn1, bool btn2, Ms now);
    // Later ticks: debounced edges. Returns true exactly once, on the tick the gesture fires.
    bool step(Edge e1, Edge e2, Ms now);

    bool fired() const { return state_ == State::Fired; }
    State state() const { return state_; }

private:
    Ms hold_;
    State state_ = State::Armed;
    Ms bootTime_ = 0;
};

}  // namespace kp
