// Top-level keypad logic (contracts/core-interfaces.md "Top-level object").
// Composes the debouncers, the two key channels, the gap source, the status LED and the
// boot gesture. Plain C++ only (NFR-08, Constitution II).
#pragma once

#include "boot_gesture.h"
#include "debouncer.h"
#include "gap_source.h"
#include "interfaces.h"
#include "key_channel.h"
#include "led_logic.h"

namespace kp {

struct Inputs {   // raw pin levels already converted: true = active
    bool btn[2];  // BTN_1, BTN_2          (LOW -> true, FR-50)
    bool sw[2];   // SW_DOUBLE_1, SW_DOUBLE_2 (LOW -> true)
};

struct Outputs {      // levels to write: true = HIGH
    bool modeLed[2];  // LED_DOUBLE_1/2, FR-41
    bool statusLed;   // LED_STATUS (LED_BOARD mirrors it), FR-43
};

struct Timing {  // filled from config.h by the caller (NFR-07)
    Ms debounce, tapHold, gapMin, gapMax;
    Ms repeatGap;  // FR-37: min key-up between two sequences of the same button
    Ms pairingResetHold;
    Ms fastHalfPeriod, slowHalfPeriod;
    bool wakeOnRawPress;  // research R9 outcome
};

class Keypad {
public:
    Keypad(const Timing& timing, const Clock& clock, Random& random, HidSink& sink,
           EventLog& log);

    // NFR-03: call every <= 2 ms (the device calls it every 1 ms). The first call is "boot"
    // (FR-08, FR-42).
    Outputs tick(const Inputs& in, LinkState link);

private:
    const Clock& clock_;
    HidSink& sink_;
    EventLog& log_;

    Debouncer btn_[2];
    Debouncer sw_[2];
    GapSource gap_;    // declared before ch_, which hold a reference to it
    KeyChannel ch_[2];
    StatusLed statusLed_;
    BootGesture gesture_;
    bool booted_ = false;
    LinkState prevLink_ = LinkState::Waiting;
    bool forcePairing_ = false;  // FR-08: gesture fired, link not yet Ready again
};

}  // namespace kp
