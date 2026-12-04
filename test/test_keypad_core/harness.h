// Drives kp::Keypad one 1 ms tick at a time with fakes (NFR-08).
#pragma once

#include "config.h"
#include "fakes.h"
#include "keypad.h"

namespace fake {

inline kp::Timing defaultTiming() {
    kp::Timing t{};
    t.debounce = cfg::DEBOUNCE_MS;
    t.tapHold = cfg::TAP_HOLD_MS;
    t.gapMin = cfg::DOUBLE_GAP_MIN_MS;
    t.gapMax = cfg::DOUBLE_GAP_MAX_MS;
    t.repeatGap = cfg::DOUBLE_REPEAT_GAP_MS;  // FR-37
    t.pairingResetHold = cfg::PAIRING_RESET_HOLD_MS;
    t.fastHalfPeriod = cfg::STATUS_FAST_HALF_MS;
    t.slowHalfPeriod = cfg::STATUS_SLOW_HALF_MS;
    t.wakeOnRawPress = false;
    return t;
}

// Random value that GapSource maps to exactly `gapMs` (no rejection for small values).
inline uint32_t rawForGap(Ms gapMs) { return gapMs - cfg::DOUBLE_GAP_MIN_MS; }

constexpr Ms DEB = cfg::DEBOUNCE_MS;
constexpr Ms HOLD = cfg::TAP_HOLD_MS;
constexpr Ms REPEAT = cfg::DOUBLE_REPEAT_GAP_MS;  // FR-37, D19
// Default gap for sequence tests; must lie in [DOUBLE_GAP_MIN_MS, DOUBLE_GAP_MAX_MS] (FR-32, D20:
// 75 is the range minimum). With HOLD = 25 a default sequence lasts t .. t + 100.
constexpr Ms GAP = 75;
static_assert(GAP >= cfg::DOUBLE_GAP_MIN_MS && GAP <= cfg::DOUBLE_GAP_MAX_MS, "FR-32: test gap out of range");

struct Harness {
    FakeClock clock;
    RecordingSink sink{clock};
    RecordingLog log;
    ScriptedRandom rnd;
    kp::Timing timing;
    kp::Keypad keypad;
    kp::Inputs in{{false, false}, {false, false}};
    kp::LinkState link = kp::LinkState::Ready;
    kp::Outputs out{{false, false}, false};

    explicit Harness(const kp::Timing& t = defaultTiming(), Ms start = 0)
        : timing(t), keypad(timing, clock, rnd, sink, log) {
        clock.set(start);
    }

    // One tick at the current time, then the clock moves 1 ms.
    void tick() {
        out = keypad.tick(in, link);
        clock.advance(1);
    }
    // Ticks every ms in [now, t); afterwards clock.now() == t.
    void runUntil(Ms t) {
        while (clock.now() != t) tick();
    }
    void runFor(Ms ms) { runUntil(clock.now() + ms); }
    Ms now() const { return clock.now(); }
};

}  // namespace fake
