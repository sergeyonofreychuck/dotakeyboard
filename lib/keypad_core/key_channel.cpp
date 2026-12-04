// Key channel state machine (data-model.md §2). All time maths is wrap-safe.
#include "key_channel.h"

namespace kp {

void KeyChannel::onBoot(bool pressed) {
    buttonDown_ = pressed;
    // FR-08: a button held at boot produces nothing until it has been released once.
    state_ = pressed ? State::WaitRelease : State::Idle;
}

void KeyChannel::startSequence(Ms now) {
    sink_.keyDown(key_, Mode::Double);  // FR-30: tap 1
    t0_ = now;
    gapMs_ = gap_.draw();  // FR-32: new draw for every sequence
    state_ = State::Tap1Down;
}

void KeyChannel::poll(Ms now) {
    const Ms elapsed = now - t0_;
    const bool repeatGapOver = static_cast<Ms>(now - lastUp_) >= repeatGap_;
    switch (state_) {
        case State::Deferred:
            // FR-37, D19: tap 1 goes down once the key has been up for repeatGap_.
            if (repeatGapOver) startSequence(now);
            break;
        case State::Tap1Down:
            if (elapsed >= tapHold_) {  // FR-31: tap 1 held TAP_HOLD_MS
                sink_.keyUp(key_, Mode::Double);
                state_ = State::Gap;
            }
            break;
        case State::Gap:
            if (elapsed >= gapMs_) {  // FR-32: key-down to key-down = drawn gap
                sink_.keyDown(key_, Mode::Double);
                state_ = State::Tap2Down;
            }
            break;
        case State::Tap2Down:
            if (elapsed >= gapMs_ + tapHold_) {  // FR-31: tap 2 held TAP_HOLD_MS
                sink_.keyUp(key_, Mode::Double);
                lastUp_ = now;  // FR-37: the next sequence waits from here
                hasLastUp_ = true;
                // FR-33, FR-35: a button still held after the sequence sends nothing more.
                state_ = buttonDown_ ? State::WaitRelease : State::Idle;
            }
            break;
        default:
            // FR-37: forget lastUp_ once the gap has passed, so a millis() wrap can never
            // defer a press.
            if (hasLastUp_ && repeatGapOver) hasLastUp_ = false;
            break;
    }
}

void KeyChannel::step(Edge e, Mode mode, Ms now) {
    if (e == Edge::None) return;
    buttonDown_ = (e == Edge::Pressed);

    // FR-33, FR-34, FR-35: during a sequence, edges only update buttonDown; a repeated
    // press is ignored, not queued.
    if (inSequence()) return;

    switch (state_) {
        case State::Idle:
            if (e != Edge::Pressed) break;
            if (mode == Mode::Single) {
                sink_.keyDown(key_, Mode::Single);  // FR-20
                state_ = State::SingleHeld;
            } else if (hasLastUp_ && static_cast<Ms>(now - lastUp_) < repeatGap_) {
                // FR-37, D19: too soon after the previous sequence; deferred, not dropped.
                // The mode (Double) is fixed here (FR-35).
                state_ = State::Deferred;
            } else {
                startSequence(now);
            }
            break;
        case State::SingleHeld:
            if (e == Edge::Released) {
                sink_.keyUp(key_, Mode::Single);  // FR-20
                state_ = State::Idle;
            }
            break;
        case State::WaitRelease:
            if (e == Edge::Released) state_ = State::Idle;  // FR-08, FR-21, FR-33
            break;
        default:
            break;
    }
}

void KeyChannel::onSwitchOn() {
    // FR-21: switching to double-tap while a single-mode key is held releases it; nothing
    // more until the button has been released and pressed again.
    if (state_ == State::SingleHeld) {
        sink_.keyUp(key_, Mode::Single);
        state_ = State::WaitRelease;
    }
}

void KeyChannel::cancel() {
    // FR-07, FR-36: a running sequence or held key is abandoned without further calls.
    state_ = buttonDown_ ? State::WaitRelease : State::Idle;
}

}  // namespace kp
