// keypad_core injected interfaces (NFR-08, Constitution II).
// Contract: specs/001-ble-two-key-keypad/contracts/core-interfaces.md
//
// Only the C++ standard library may be included anywhere in lib/keypad_core.
// Every implementation of HidSink and EventLog MUST return promptly and never block: on the
// device they only post to a queue or a ring buffer (NFR-03).
#pragma once

#include <cstdint>

namespace kp {

using Ms = uint32_t;  // wraps after ~49.7 days; all maths is wrap-safe (now - t >= d)

enum class Key : uint8_t { K1 = 0x1E, K2 = 0x1F };  // FR-10 top-row usages "1" and "2"
enum class Mode : uint8_t { Single, Double };        // FR-20 / FR-30
enum class LinkState : uint8_t { Pairing, Waiting, Ready };  // FR-06, FR-43

struct Clock {  // device: millis(); tests: settable fake
    virtual Ms now() const = 0;
    virtual ~Clock() = default;
};

struct Random {  // device: esp_random(); tests: seeded or scripted (FR-32)
    virtual uint32_t next() = 0;  // uniform over [0, 2^32)
    virtual ~Random() = default;
};

struct HidSink {  // device: enqueue to the hid task; tests: recorder
    virtual void keyDown(Key k, Mode m) = 0;
    virtual void keyUp(Key k, Mode m) = 0;
    virtual void releaseAll() = 0;  // FR-07, FR-36
    virtual void clearBonds() = 0;  // FR-08
    virtual void wake() {}          // research R9; default no-op
    virtual ~HidSink() = default;
};

struct EventLog {  // device: ring buffer; tests: recorder or no-op (FR-60)
    virtual void switchChanged(uint8_t index, bool on) = 0;  // index 0 = SW_DOUBLE_1
    virtual void gesture(bool /*fired*/) {}  // FR-08, FR-60: bonds_cleared / aborted
    virtual ~EventLog() = default;
};

}  // namespace kp
