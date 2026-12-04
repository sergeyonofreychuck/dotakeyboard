// Key channel state machine: FR-07, FR-10, FR-11, FR-20, FR-21, FR-30..FR-37, FR-08
// (data-model.md §2). One per button. Channels share nothing but the HidSink, so they are
// independent (FR-11).
#pragma once

#include "debouncer.h"
#include "gap_source.h"
#include "interfaces.h"

namespace kp {

class KeyChannel {
public:
    enum class State : uint8_t { Idle, SingleHeld, Deferred, Tap1Down, Gap, Tap2Down, WaitRelease };

    KeyChannel(Key key, HidSink& sink, GapSource& gap, Ms tapHold, Ms repeatGap)
        : key_(key), sink_(sink), gap_(gap), tapHold_(tapHold), repeatGap_(repeatGap) {}

    // FR-08: a button pressed at the first sample starts in WaitRelease.
    void onBoot(bool pressed);
    // Time-driven deadlines of a double-tap sequence; call every tick (FR-31, FR-32).
    void poll(Ms now);
    // Debounced button edge, with the mode read from the debounced switch at this edge.
    void step(Edge e, Mode mode, Ms now);
    // FR-21: this channel's switch has just turned ON (debounced).
    void onSwitchOn();
    // FR-07, FR-36: link lost. Emits nothing (the Keypad sends one releaseAll()); a held
    // button must be released before it can start anything new.
    void cancel();

    State state() const { return state_; }

private:
    // A deferred start (FR-37) counts as part of the sequence for edges and switches.
    bool inSequence() const {
        return state_ == State::Deferred || state_ == State::Tap1Down || state_ == State::Gap ||
               state_ == State::Tap2Down;
    }
    void startSequence(Ms now);

    Key key_;
    HidSink& sink_;
    GapSource& gap_;
    Ms tapHold_;
    Ms repeatGap_;  // FR-37
    State state_ = State::Idle;
    bool buttonDown_ = false;  // debounced button state, tracked in every state
    Ms t0_ = 0;                // tick of tap 1 key-down
    Ms gapMs_ = 0;             // drawn per sequence (FR-32)
    Ms lastUp_ = 0;            // tick of the last tap 2 key-up (FR-37)
    bool hasLastUp_ = false;   // lastUp_ is less than repeatGap_ ago (FR-37, wrap-safe)
};

}  // namespace kp
