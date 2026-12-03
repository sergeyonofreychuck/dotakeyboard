// Bluetooth status LED pattern: FR-43.
#include "led_logic.h"

namespace kp {

bool StatusLed::update(LinkState link, bool forcePairing, Ms now) {
    // FR-43: pairing = 4 Hz blink, waiting for a bonded host = 1 Hz blink, connected = on.
    Pattern p = Pattern::On;
    if (forcePairing || link == LinkState::Pairing)
        p = Pattern::FastBlink;
    else if (link == LinkState::Waiting)
        p = Pattern::SlowBlink;

    // FR-43: a new pattern starts ON on the tick of the change, so it shows within one tick
    // (<= 100 ms required).
    if (!started_ || p != pattern_) {
        started_ = true;
        pattern_ = p;
        phaseStart_ = now;
    }

    if (pattern_ == Pattern::On) return true;
    const Ms half = pattern_ == Pattern::FastBlink ? fastHalf_ : slowHalf_;
    return ((now - phaseStart_) / half) % 2 == 0;
}

}  // namespace kp
