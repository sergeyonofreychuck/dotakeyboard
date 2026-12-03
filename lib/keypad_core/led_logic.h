// Bluetooth status LED pattern: FR-43 (data-model.md §6). LED_BOARD mirrors it (device side).
#pragma once

#include "interfaces.h"

namespace kp {

class StatusLed {
public:
    enum class Pattern : uint8_t { FastBlink, SlowBlink, On };

    StatusLed(Ms fastHalfMs, Ms slowHalfMs) : fastHalf_(fastHalfMs), slowHalf_(slowHalfMs) {}

    // Returns the LED level for this tick. `forcePairing` shows the pairing pattern after the
    // boot gesture cleared the bonds (FR-08).
    bool update(LinkState link, bool forcePairing, Ms now);

private:
    Ms fastHalf_;
    Ms slowHalf_;
    bool started_ = false;
    Pattern pattern_ = Pattern::On;
    Ms phaseStart_ = 0;
};

}  // namespace kp
