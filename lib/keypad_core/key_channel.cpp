// Key channel state machine (data-model.md §2). All time maths is wrap-safe.
#include "key_channel.h"

namespace kp {

void KeyChannel::onBoot(bool pressed) {
    buttonDown_ = pressed;
    // FR-08: a button held at boot produces nothing until it has been released once.
    state_ = pressed ? State::WaitRelease : State::Idle;
}

void KeyChannel::startSequence(Ms now) {
    sink_.keyDown(key_, seqMode_);  // FR-20 single tap / FR-30 tap 1
    t0_ = now;
    // FR-32: a new draw for every double tap; a single tap draws nothing (D21).
    if (seqMode_ == Mode::Double) gapMs_ = gap_.draw();
    state_ = State::Tap1Down;
}

void KeyChannel::endSequence(Ms now) {
    lastUp_ = now;  // FR-37, D21: the next sequence of either mode waits from here
    hasLastUp_ = true;
    // FR-20, FR-33, FR-35: a button still held after the sequence sends nothing more.
    state_ = buttonDown_ ? State::WaitRelease : State::Idle;
}

void KeyChannel::poll(Ms now) {
    const Ms elapsed = now - t0_;
    const bool repeatGapOver = static_cast<Ms>(now - lastUp_) >= repeatGap_;
    switch (state_) {
        case State::Deferred:
            // FR-37, FR-22, D19, D21: tap 1 goes down once the key has been up for repeatGap_.
            if (repeatGapOver) startSequence(now);
            break;
        case State::Tap1Down:
            if (elapsed >= tapHold_) {  // FR-31: the tap is held TAP_HOLD_MS (FR-20: also single)
                sink_.keyUp(key_, seqMode_);
                if (seqMode_ == Mode::Single) {
                    endSequence(now);  // FR-20, D21: one tap per press
                } else {
                    state_ = State::Gap;
                }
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
                endSequence(now);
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

    // FR-20, FR-22, FR-33, FR-34, FR-35: during a sequence (single or double, deferred or
    // running), edges only update buttonDown; a repeated press is ignored, not queued.
    if (inSequence()) return;

    switch (state_) {
        case State::Idle:
            if (e != Edge::Pressed) break;
            seqMode_ = mode;  // FR-21, FR-35: fixed for the whole sequence
            if (hasLastUp_ && static_cast<Ms>(now - lastUp_) < repeatGap_) {
                // FR-37, FR-22, D19, D21: too soon after the previous sequence, in either
                // mode; deferred, not dropped.
                state_ = State::Deferred;
            } else {
                startSequence(now);
            }
            break;
        case State::WaitRelease:
            if (e == Edge::Released) state_ = State::Idle;  // FR-08, FR-20, FR-33
            break;
        default:
            break;
    }
}

void KeyChannel::cancel() {
    // FR-07, FR-22, FR-36: a running or deferred sequence is abandoned without further calls.
    state_ = buttonDown_ ? State::WaitRelease : State::Idle;
}

}  // namespace kp
