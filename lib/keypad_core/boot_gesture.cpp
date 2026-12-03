// Boot pairing-reset gesture: FR-08. Never emits key events: the key channels of buttons held
// at boot are already in WaitRelease.
#include "boot_gesture.h"

namespace kp {

void BootGesture::onBoot(bool btn1, bool btn2, Ms now) {
    bootTime_ = now;
    // FR-08: only both buttons pressed at power-up arm the gesture.
    state_ = (btn1 && btn2) ? State::Holding : State::Aborted;
}

bool BootGesture::step(Edge e1, Edge e2, Ms now) {
    if (state_ != State::Holding) return false;
    // FR-08: releasing either button before the hold time aborts; bonds are kept.
    if (e1 == Edge::Released || e2 == Edge::Released) {
        state_ = State::Aborted;
        return false;
    }
    if (static_cast<Ms>(now - bootTime_) >= hold_) {
        state_ = State::Fired;
        return true;
    }
    return false;
}

}  // namespace kp
