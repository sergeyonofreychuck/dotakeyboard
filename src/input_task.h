// The 1 ms `input` task: reads the four inputs, runs the keypad core, drives the LEDs
// (research R7; NFR-03, FR-42, FR-43, FR-50).
#pragma once

#include <cstdint>

#include "interfaces.h"
#include "keypad.h"

namespace dk {

class MillisClock : public kp::Clock {  // millis()
public:
    kp::Ms now() const override;
};

class EspRandom : public kp::Random {  // FR-32: hardware RNG (esp_random)
public:
    uint32_t next() override;
};

class LogEventLog : public kp::EventLog {  // FR-60: `SW` lines via the ring buffer
public:
    explicit LogEventLog(const kp::Clock& clock) : clock_(clock) {}
    void switchChanged(uint8_t index, bool on) override;
    void gesture(bool fired) override;  // FR-08, FR-60

private:
    const kp::Clock& clock_;
};

// Starts the `input` task (priority 5, core 1). The core's sink must not block (NFR-03).
void inputTaskStart(kp::Keypad& keypad);

}  // namespace dk
