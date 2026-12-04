// Double-tap tests (NFR-08): FR-21, FR-22, FR-30..FR-35, FR-37, FR-11; D21 (single taps
// across mode changes).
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

// FR-11: button 2 in single mode (one tap, D21) during the button 1 sequence; no interference.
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
    expectCall(k2[1], Op::Up, Key::K2, Mode::Single, 155 + HOLD);  // FR-20: release ignored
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
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectCall(h.sink.calls[4], Op::Down, Key::K1, Mode::Single, 2100 + DEB);
    expectCall(h.sink.calls[5], Op::Up, Key::K1, Mode::Single, 2100 + DEB + HOLD);
}

// FR-21, D21: switch ON during a single tap lets it finish as a single tap; the held press
// never starts a double tap; the next press does.
void test_switch_on_during_single_tap_finishes() {
    Harness h;
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;  // single key-down at 125
    h.runUntil(110);
    h.in.sw[0] = true;  // debounced ON at 135, inside the tap
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
    expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 125 + HOLD);
    h.in.btn[0] = false;
    h.runUntil(1100);
    h.in.btn[0] = true;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectSequence(h.sink.calls, 2, Key::K1, 1100 + DEB, GAP);
}

// FR-21, FR-37: switch ON while a single tap is deferred keeps it single.
void test_switch_on_during_deferred_single_tap_keeps_single() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;   // tap 125 / 150
    h.runUntil(126);
    h.in.btn[0] = false;  // confirmed 151
    h.runUntil(152);
    h.in.btn[0] = true;   // confirmed 177: deferred to 150 + REPEAT = 200
    h.runUntil(160);
    h.in.sw[0] = true;    // debounced ON at 185, inside the deferral
    h.runUntil(1000);     // button still held
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectCall(h.sink.calls[2], Op::Down, Key::K1, Mode::Single, 150 + REPEAT);
    expectCall(h.sink.calls[3], Op::Up, Key::K1, Mode::Single, 150 + REPEAT + HOLD);
}

// FR-21 (mirrors AT-10): switch ON while the button is still held after its single tap: no
// double tap for that press; the next press is a double tap.
void test_switch_on_while_held_after_single_tap() {
    Harness h;
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;  // tap 125 / 150
    h.runUntil(200);
    h.in.sw[0] = true;  // debounced ON at 225, button held
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 125 + HOLD);
    h.in.btn[0] = false;
    h.runUntil(2100);
    h.in.btn[0] = true;
    h.runUntil(3000);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectSequence(h.sink.calls, 2, Key::K1, 2100 + DEB, GAP);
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
    {  // switch confirmed 1 ms after the press edge -> one single tap (FR-21, D21)
        Harness h;
        h.runUntil(100);
        h.in.btn[0] = true;  // confirmed at 125
        h.tick();
        h.in.sw[0] = true;  // confirmed at 126
        h.runUntil(1000);
        TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
        expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
        expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 125 + HOLD);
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

// ---- FR-37, D19: at least REPEAT ms key-up between two sequences of the same button ----

// Starts a default sequence on key 1, confirmed at t = 125 (raw press 100, raw release 130,
// confirmed 155), with one more gap value queued for the next sequence. Returns E, the tick
// of its tap 2 key-up.
Ms firstSequence(Harness& h) {
    h.in.sw[0] = true;
    h.rnd.push(rawForGap(GAP));
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(130);
    h.in.btn[0] = false;
    return 100 + DEB + GAP + HOLD;
}

// Raw press so that it is confirmed on tick c.
void pressConfirmedAt(Harness& h, Ms c, int n = 0) {
    h.runUntil(c - DEB);
    h.in.btn[n] = true;
}

void test_repeat_gap_matches_fr37() {
    TEST_ASSERT_EQUAL_UINT32(50, cfg::DOUBLE_REPEAT_GAP_MS);
}

// The next press confirmed on the very tick of tap 2's key-up waits REPEAT ms.
void test_press_on_tap2_up_tick_is_deferred() {
    Harness h;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e);
    h.runUntil(e + 300);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 0, Key::K1, 100 + DEB, GAP);
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

void test_press_inside_repeat_gap_is_deferred() {
    Harness h;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e + 20);
    h.runUntil(e + 300);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

void test_press_after_repeat_gap_starts_at_once() {
    Harness h;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e + REPEAT + 10);
    h.runUntil(e + 300);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT + 10, GAP);
}

// FR-34: presses while the start is deferred are ignored, not queued. With the default
// 25 ms debounce a release and a new press take >= 50 ms, so this uses a 5 ms debounce.
void test_presses_during_deferral_ignored() {
    kp::Timing t = defaultTiming();
    t.debounce = 5;
    Harness h(t);
    h.in.sw[0] = true;
    h.rnd.push(rawForGap(GAP));
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;   // confirmed 105
    h.runUntil(110);
    h.in.btn[0] = false;  // confirmed 115
    const Ms e = 105 + GAP + HOLD;
    h.runUntil(e - 5);
    h.in.btn[0] = true;   // confirmed at e: deferred until e + REPEAT
    for (Ms raw = e + 5; raw + 10 < e + REPEAT; raw += 20) {
        h.runUntil(raw);
        h.in.btn[0] = false;
        h.runUntil(raw + 10);
        h.in.btn[0] = true;  // another press confirmed inside the deferral
    }
    h.runUntil(e + REPEAT - 1);
    h.in.btn[0] = false;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

// FR-33: releasing the button while the start is deferred changes nothing.
void test_release_during_deferral_still_sends_two_taps() {
    Harness h;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e);
    h.runUntil(e + 1);
    h.in.btn[0] = false;  // release confirmed at e + 26, inside the deferral
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

// FR-35: the mode read at the confirmed press is kept through the deferral.
void test_switch_off_during_deferral_keeps_double() {
    Harness h;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e);
    h.runUntil(e + 1);
    h.in.sw[0] = false;  // switch OFF confirmed at e + 26, inside the deferral
    h.runUntil(2000);    // button still held
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

// FR-11: key 1's repeat gap never delays key 2.
void test_other_key_not_deferred() {
    Harness h;
    h.in.sw[1] = true;
    const Ms e = firstSequence(h);
    pressConfirmedAt(h, e + 10, 1);
    h.runUntil(2000);
    std::vector<Call> k2 = h.sink.forKey(Key::K2);
    TEST_ASSERT_EQUAL_size_t(4, k2.size());
    expectSequence(k2, 0, Key::K2, e + 10, GAP);
}

// FR-22, FR-37, D21: a single tap right after a double tap waits for the repeat gap too.
void test_single_after_double_is_deferred() {
    Harness h;
    const Ms e = firstSequence(h);
    h.in.sw[0] = false;  // raw at 130, confirmed 155, during the sequence (FR-35)
    pressConfirmedAt(h, e + 10);
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectCall(h.sink.calls[4], Op::Down, Key::K1, Mode::Single, e + REPEAT);
    expectCall(h.sink.calls[5], Op::Up, Key::K1, Mode::Single, e + REPEAT + HOLD);
}

// FR-22, FR-37, D21: a double tap right after a single tap waits for the repeat gap.
void test_double_after_single_is_deferred() {
    Harness h;
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;   // single tap 125 / 150
    h.runUntil(126);
    h.in.btn[0] = false;  // confirmed 151
    h.runUntil(130);
    h.in.sw[0] = true;    // confirmed 155
    h.runUntil(152);
    h.in.btn[0] = true;   // confirmed 177 in double mode: deferred to 200
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
    expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 125 + HOLD);
    expectSequence(h.sink.calls, 2, Key::K1, 125 + HOLD + REPEAT, GAP);
}

// After a button held past the sequence (WaitRelease), the next press is still held to REPEAT.
void test_press_after_wait_release_still_deferred() {
    Harness h;
    h.in.sw[0] = true;
    h.rnd.push(rawForGap(GAP));
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;  // confirmed 125, held past the end
    const Ms e = 100 + DEB + GAP + HOLD;
    h.runUntil(e - DEB + 1);
    h.in.btn[0] = false;  // release confirmed at e + 1 (WaitRelease -> Idle)
    pressConfirmedAt(h, e + 2 + DEB);  // raw press at e + 2, confirmed at e + 27
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(8, h.sink.calls.size());
    expectSequence(h.sink.calls, 4, Key::K1, e + REPEAT, GAP);
}

}  // namespace

void run_double_tap_tests() {
    RUN_TEST(test_one_press_sends_two_taps);
    RUN_TEST(test_gap_extremes);
    RUN_TEST(test_hold_or_early_release_changes_nothing);
    RUN_TEST(test_press_during_sequence_ignored_and_after_starts_new);
    RUN_TEST(test_other_key_independent);
    RUN_TEST(test_switch_change_during_sequence_applies_next_press);
    RUN_TEST(test_switch_on_during_single_tap_finishes);
    RUN_TEST(test_switch_on_during_deferred_single_tap_keeps_single);
    RUN_TEST(test_switch_on_while_held_after_single_tap);
    RUN_TEST(test_mode_sampled_at_confirmed_press_edge);
    RUN_TEST(test_repeat_gap_matches_fr37);
    RUN_TEST(test_press_on_tap2_up_tick_is_deferred);
    RUN_TEST(test_press_inside_repeat_gap_is_deferred);
    RUN_TEST(test_press_after_repeat_gap_starts_at_once);
    RUN_TEST(test_presses_during_deferral_ignored);
    RUN_TEST(test_release_during_deferral_still_sends_two_taps);
    RUN_TEST(test_switch_off_during_deferral_keeps_double);
    RUN_TEST(test_other_key_not_deferred);
    RUN_TEST(test_single_after_double_is_deferred);
    RUN_TEST(test_double_after_single_is_deferred);
    RUN_TEST(test_press_after_wait_release_still_deferred);
}
