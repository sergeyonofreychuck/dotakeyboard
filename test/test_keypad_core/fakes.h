// Test doubles for keypad_core (NFR-08; contracts/core-interfaces.md "Test doubles").
#pragma once

#include <unity.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "interfaces.h"

namespace fake {

using kp::Key;
using kp::Mode;
using kp::Ms;

struct FakeClock : kp::Clock {
    Ms t = 0;
    Ms now() const override { return t; }
    void set(Ms ms) { t = ms; }
    void advance(Ms ms) { t += ms; }
};

// Returns the given values in order; fails the test if it runs out.
struct ScriptedRandom : kp::Random {
    std::vector<uint32_t> values;
    std::size_t pos = 0;
    ScriptedRandom() = default;
    explicit ScriptedRandom(std::vector<uint32_t> v) : values(std::move(v)) {}
    void push(uint32_t v) { values.push_back(v); }
    uint32_t next() override {
        if (pos >= values.size()) {
            TEST_FAIL_MESSAGE("ScriptedRandom ran out of values");
            return 0;
        }
        return values[pos++];
    }
};

// xorshift32, for distribution tests.
struct SeededRandom : kp::Random {
    uint32_t s;
    explicit SeededRandom(uint32_t seed = 0x12345678u) : s(seed ? seed : 1u) {}
    uint32_t next() override {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
};

enum class Op : uint8_t { Down, Up, ReleaseAll, ClearBonds, Wake };

struct Call {
    Op op;
    Key key;
    Mode mode;
    Ms t;
};

struct RecordingSink : kp::HidSink {
    const FakeClock& clock;
    std::vector<Call> calls;
    explicit RecordingSink(const FakeClock& c) : clock(c) {}

    void keyDown(Key k, Mode m) override { calls.push_back({Op::Down, k, m, clock.now()}); }
    void keyUp(Key k, Mode m) override { calls.push_back({Op::Up, k, m, clock.now()}); }
    void releaseAll() override { calls.push_back({Op::ReleaseAll, Key::K1, Mode::Single, clock.now()}); }
    void clearBonds() override { calls.push_back({Op::ClearBonds, Key::K1, Mode::Single, clock.now()}); }
    void wake() override { calls.push_back({Op::Wake, Key::K1, Mode::Single, clock.now()}); }

    std::size_t count(Op op, Key k) const {
        std::size_t n = 0;
        for (const auto& c : calls) n += (c.op == op && c.key == k);
        return n;
    }
    std::size_t count(Op op) const {
        std::size_t n = 0;
        for (const auto& c : calls) n += (c.op == op);
        return n;
    }
    // Calls of key operations (Down/Up) for one key, in order.
    std::vector<Call> forKey(Key k) const {
        std::vector<Call> out;
        for (const auto& c : calls)
            if ((c.op == Op::Down || c.op == Op::Up) && c.key == k) out.push_back(c);
        return out;
    }
    const Call& last() const { return calls.back(); }
    void clear() { calls.clear(); }
};

struct RecordingLog : kp::EventLog {
    std::vector<std::pair<uint8_t, bool>> switches;
    std::vector<bool> gestures;
    void switchChanged(uint8_t index, bool on) override { switches.emplace_back(index, on); }
    void gesture(bool fired) override { gestures.push_back(fired); }
};

}  // namespace fake
