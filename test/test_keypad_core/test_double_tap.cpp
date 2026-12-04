// Double-tap tests (NFR-08): FR-21, FR-30..FR-35, FR-11.
#include <unity.h>

#include <vector>

#include "harness.h"

using namespace fake;
using kp::Key;
using kp::Mode;

namespace {

void expectCall(const Call& c, Op op, Key k, Mode m, Ms t) {
    TEST_ASSERT_TRUE_MESSAGE(c.op == op, "op");
    TEST_ASSERT_TRUE_MESSAGE(c.key == k, "key");
    TEST_ASSERT_TRUE_MESSAGE(c.mode == m, "mode");
    TEST_ASSERT_EQUAL_UINT32(t, c.t);
}

// Asserts the 4 calls of one sequence starting at t with gap g.
void expectSequence(const std::vector<Call>& calls, std::size_t from, Key k, Ms t, Ms g) {
    TEST_ASSERT_TRUE(calls.size() >= from + 4);
    expectCall(calls[from + 0], Op::Down, k, Mode::Double, t);         // FR-30
    expectCall(calls[from + 1], Op::Up, k, Mode::Double, t + HOLD);    // FR-31
    expectCall(calls[from + 2], Op::Down, k, Mode::Double, t + g);     // FR-32
    expectCall(calls[from + 3], Op::Up, k, Mode::Double, t + g + HOLD);
}

// Switch 1 ON from boot, gap GAP (75 ms) unless noted.
struct DoubleHarness : Harness {
    DoubleHarness() {
        in.sw[0] = true;
        rnd.push(rawForGap(GAP));
    }
};

// FR-30, FR-31, FR-32: exactly 4 calls at exact times.
void test_one_press_sends_two_taps() {
    DoubleHarness h;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(200);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectSequence(h.sink.calls, 0, Key::K1, 100 + DEB, GAP);
}

// FR-32: the gap is the drawn value, at both extremes.
void test_gap_extremes() {
    Harness h;
    h.in.sw[0] = true;
    h.rnd.push(rawForGap(cfg::DOUBLE_GAP_MIN_MS));
    h.rnd.push(rawForGap(cfg::DOUBLE_GAP_MAX_MS));
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(150);
    h.in.btn[0] = false;
    h.runUntil(1000);
    h.in.btn[0] = true;
    h.runUntil(1050);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 0, Key::K1, 100 + DEB, cfg::DOUBLE_GAP_MIN_MS);
    expectSequence(h.sink.calls, 4, Key::K1, 1000 + DEB, cfg::DOUBLE_GAP_MAX_MS);
}

// FR-33: holding the button changes nothing, and neither does an early release.
void test_hold_or_early_release_changes_nothing() {
    {
        DoubleHarness h;
        h.runUntil(100);
        h.in.btn[0] = true;
        h.runUntil(100 + DEB + 3000);
        TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
        expectSequence(h.sink.calls, 0, Key::K1, 100 + DEB, GAP);
    }
    {
        DoubleHarness h;
        h.runUntil(100);
        h.in.btn[0] = true;
        h.runUntil(100 + DEB + 10);  // raw release at t+10
        h.in.btn[0] = false;
        h.runUntil(2000);
        TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
        expectSequence(h.sink.calls, 0, Key::K1, 100 + DEB, GAP);
    }
}

// FR-34: a second press during the sequence is ignored; a press after it starts a new one.
void test_press_during_sequence_ignored_and_after_starts_new() {
    DoubleHarness h;
    h.rnd.push(rawForGap(cfg::DOUBLE_GAP_MAX_MS));  // gap of the second sequence
    const Ms t = 100 + DEB;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(130);
    h.in.btn[0] = false;        // debounced release at 155
    h.runUntil(t + 65 - DEB);  // debounced press at t+65, inside the sequence (ends t+GAP+HOLD)
    h.in.btn[0] = true;
    h.runUntil(t + 200 - DEB);
    h.in.btn[0] = false;
    h.runUntil(t + 400 - DEB);  // debounced press at t+400, after the sequence ended
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectSequence(h.sink.calls, 0, Key::K1, t, GAP);
    h.in.btn[0] = true;
    h.runUntil(t + 450 - DEB);
    h.in.btn[0] = false;
    h.runUntil(3000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, t + 400, cfg::DOUBLE_GAP_MAX_MS);
}

// FR-11: button 2 in single mode during the button 1 sequence; no interference.
void test_other_key_independent() {
    DoubleHarness h;
    const Ms t = 100 + DEB;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(130);
    h.in.btn[1] = true;  // key 2 down at 155, during key 1's sequence
    h.runUntil(t + GAP - DEB);
    h.in.btn[1] = false;  // key 2 up at t+GAP (same tick as key 1 tap 2 down)
    h.in.btn[0] = false;
    h.runUntil(2000);
    std::vector<Call> k1 = h.sink.forKey(Key::K1);
    std::vector<Call> k2 = h.sink.forKey(Key::K2);
    TEST_ASSERT_EQUAL_size_t(4, k1.size());
    expectSequence(k1, 0, Key::K1, t, GAP);
    TEST_ASSERT_EQUAL_size_t(2, k2.size());
    expectCall(k2[0], Op::Down, Key::K2, Mode::Single, 155);
    expectCall(k2[1], Op::Up, Key::K2, Mode::Single, t + GAP);
}

// FR-35: a switch change during the sequence does not affect it; a button held past the end
// produces no single-mode key-down; the next press uses the new mode.
void test_switch_change_during_sequence_applies_next_press() {
    DoubleHarness h;
    const Ms t = 100 + DEB;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(t + 50 - DEB);
    h.in.sw[0] = false;  // debounced OFF at t+50, inside the sequence (ends t+GAP+HOLD)
    h.runUntil(2000);    // button still held past the end
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectSequence(h.sink.calls, 0, Key::K1, t, GAP);
    h.in.btn[0] = false;
    h.runUntil(2100);
    h.in.btn[0] = true;
    h.runUntil(2200);
    TEST_ASSERT_EQUAL_size_t(5, h.sink.calls.size());
    expectCall(h.sink.calls[4], Op::Down, Key::K1, Mode::Single, 2100 + DEB);
}

// FR-21: switch ON while a single-mode key is held releases it; no sequence until the
// button has been released and pressed again.
void test_switch_on_while_single_held() {
    Harness h;
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;  // single key-down at 125
    h.runUntil(200);
    h.in.sw[0] = true;  // debounced ON at 225
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
    expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 200 + DEB);
    h.in.btn[0] = false;
    h.runUntil(1100);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    h.in.btn[0] = true;
    h.runUntil(1200);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectSequence(h.sink.calls, 2, Key::K1, 1100 + DEB, GAP);
}

// The mode is the debounced switch state at the confirmed press edge.
void test_mode_sampled_at_confirmed_press_edge() {
    {  // switch confirmed 1 ms before the press edge -> double
        Harness h;
        h.rnd.push(rawForGap(GAP));
        h.runUntil(99);
        h.in.sw[0] = true;  // confirmed at 124
        h.tick();
        h.in.btn[0] = true;  // confirmed at 125
        h.runUntil(1000);
        TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
        expectSequence(h.sink.calls, 0, Key::K1, 125, GAP);
    }
    {  // switch confirmed 1 ms after the press edge -> single, then FR-21 releases it
        Harness h;
        h.runUntil(100);
        h.in.btn[0] = true;  // confirmed at 125
        h.tick();
        h.in.sw[0] = true;  // confirmed at 126
        h.runUntil(1000);
        TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
        expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
        expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 126);
    }
    {  // both confirmed on the same tick: the switch is processed first -> double
        Harness h;
        h.rnd.push(rawForGap(GAP));
        h.runUntil(100);
        h.in.sw[0] = true;
        h.in.btn[0] = true;
        h.runUntil(1000);
        TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
        expectSequence(h.sink.calls, 0, Key::K1, 125, GAP);
    }
}

}  // namespace

void run_double_tap_tests() {
    RUN_TEST(test_one_press_sends_two_taps);
    RUN_TEST(test_gap_extremes);
    RUN_TEST(test_hold_or_early_release_changes_nothing);
    RUN_TEST(test_press_during_sequence_ignored_and_after_starts_new);
    RUN_TEST(test_other_key_independent);
    RUN_TEST(test_switch_change_during_sequence_applies_next_press);
    RUN_TEST(test_switch_on_while_single_held);
    RUN_TEST(test_mode_sampled_at_confirmed_press_edge);
}
