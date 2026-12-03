// Key channel state machine: FR-10, FR-11, FR-20, FR-08 (data-model.md §2).
#include "key_channel.h"

namespace kp {

void KeyChannel::onBoot(bool pressed) {
    buttonDown_ = pressed;
    // FR-08: a button held at boot produces nothing until it has been released once.
    state_ = pressed ? State::WaitRelease : State::Idle;
}

void KeyChannel::step(Edge e, Mode mode, Ms now) {
    (void)now;  // used by the double-tap states (T031)
    if (e == Edge::None) return;
    buttonDown_ = (e == Edge::Pressed);

    switch (state_) {
        case State::Idle:
            if (e == Edge::Pressed && mode == Mode::Single) {
                sink_.keyDown(key_, Mode::Single);  // FR-20: key-down on the debounced press
                state_ = State::SingleHeld;
            }
            // EXTENSION POINT (T031): Mode::Double starts a double-tap sequence.
            break;
        case State::SingleHeld:
            if (e == Edge::Released) {
                sink_.keyUp(key_, Mode::Single);  // FR-20: held key is held on the host
                state_ = State::Idle;
            }
            break;
        case State::WaitRelease:
            if (e == Edge::Released) state_ = State::Idle;  // FR-08
            break;
    }
}

}  // namespace kp
