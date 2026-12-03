// Key channel state machine: FR-10, FR-11, FR-20, FR-08 (data-model.md §2).
// One per button. Channels share nothing but the HidSink, so they are independent (FR-11).
#pragma once

#include "debouncer.h"
#include "interfaces.h"

namespace kp {

class KeyChannel {
public:
    enum class State : uint8_t { Idle, SingleHeld, WaitRelease };
    // EXTENSION POINT (T031): double-tap states Tap1Down, Gap, Tap2Down.

    KeyChannel(Key key, HidSink& sink) : key_(key), sink_(sink) {}

    // FR-08: a button pressed at the first sample starts in WaitRelease.
    void onBoot(bool pressed);
    // Debounced button edge with the mode read from the switch at this edge.
    void step(Edge e, Mode mode, Ms now);
    // EXTENSION POINT (T038): cancel() on link loss.

    State state() const { return state_; }

private:
    Key key_;
    HidSink& sink_;
    State state_ = State::Idle;
    bool buttonDown_ = false;  // debounced button state, tracked in every state
};

}  // namespace kp
