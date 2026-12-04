// Single-mode tests (NFR-08): FR-20–FR-22, FR-37 (D21: one tap per press, like a pedal),
// FR-11, FR-08 (held at boot), FR-51/FR-52, FR-06, NFR-01, constitution V.
#include <unity.h>

#include "harness.h"

using namespace fake;
using kp::Key;
using kp::LinkState;
using kp::Mode;

namespace {

void expectCall(const Call& c, Op op, Key k, Mode m, Ms t) {
    TEST_ASSERT_TRUE(c.op == op);
    TEST_ASSERT_TRUE(c.key == k);
    TEST_ASSERT_TRUE(c.mode == m);
    TEST_ASSERT_EQUAL_UINT32(t, c.t);
}

// One single tap: key-down at t, key-up HOLD later (FR-20, FR-31).
void expectTap(const std::vector<Call>& calls, std::size_t from, Key k, Ms t) {
    TEST_ASSERT_TRUE(calls.size() >= from + 2);
    expectCall(calls[from + 0], Op::Down, k, Mode::Single, t);
    expectCall(calls[from + 1], Op::Up, k, Mode::Single, t + HOLD);
}

kp::Timing fastDebounce() {
    kp::Timing t = defaultTiming();
    t.debounce = 5;
    return t;
}

// FR-20, NFR-01: the key-down is sent on the tick the debounce completes, the key-up
// TAP_HOLD_MS later, and the release sends nothing.
void test_press_sends_one_tap() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(100 + DEB);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.calls.size());
    h.tick();  // t = 125
    TEST_ASSERT_EQUAL_size_t(1, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
    h.runUntil(200);
    h.in.btn[0] = false;
    h.runUntil(400);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K1, 125);
}

// FR-20, constitution V: a 10 s hold gives one press/release, no repeats.
void test_ten_second_hold_gives_one_tap() {
    Harness h;
    h.runUntil(100);
    h.in.btn[1] = true;
    h.runUntil(10100);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K2, 125);
}

// FR-20: a release confirmed during the tap changes nothing.
void test_early_release_changes_nothing() {
    Harness h(fastDebounce());
    h.runUntil(100);
    h.in.btn[0] = true;   // confirmed 105
    h.runUntil(106);
    h.in.btn[0] = false;  // confirmed 111, inside the tap
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K1, 105);
}

// FR-11: the two keys tap independently; their taps may overlap.
void test_two_keys_tap_independently() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;  // K1 confirmed 125
    h.runUntil(110);
    h.in.btn[1] = true;  // K2 confirmed 135
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 125);
    expectCall(h.sink.calls[1], Op::Down, Key::K2, Mode::Single, 135);
    expectCall(h.sink.calls[2], Op::Up, Key::K1, Mode::Single, 150);
    expectCall(h.sink.calls[3], Op::Up, Key::K2, Mode::Single, 160);
}

// FR-08: a button held at boot sends nothing until it is released and pressed again.
void test_button_held_at_boot_is_ignored_until_released() {
    Harness h;
    h.in.btn[0] = true;  // pressed at the first tick
    h.runUntil(1000);
    h.in.btn[0] = false;
    h.runUntil(1500);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.calls.size());
    h.in.btn[0] = true;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K1, 1500 + DEB);
}

// FR-22, FR-37: a press confirmed 27 ms after the previous tap's key-up waits until the key
// has been up for REPEAT ms.
void test_single_after_single_is_deferred() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;   // tap 125 / 150
    h.runUntil(126);
    h.in.btn[0] = false;  // confirmed 151
    h.runUntil(152);
    h.in.btn[0] = true;   // confirmed 177
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K1, 125);
    expectTap(h.sink.calls, 2, Key::K1, 150 + REPEAT);
}

// FR-37: a press after the repeat gap starts at once.
void test_single_after_repeat_gap_starts_at_once() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;   // tap 125 / 150
    h.runUntil(126);
    h.in.btn[0] = false;  // confirmed 151
    h.runUntil(210 - DEB);
    h.in.btn[0] = true;   // confirmed 210
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectTap(h.sink.calls, 2, Key::K1, 210);
}

// FR-22, FR-34: a press during a running single tap is ignored, not queued.
void test_press_during_single_tap_ignored() {
    Harness h(fastDebounce());
    h.runUntil(100);
    h.in.btn[0] = true;   // confirmed 105, tap 105 / 130
    h.runUntil(107);
    h.in.btn[0] = false;  // confirmed 112
    h.runUntil(113);
    h.in.btn[0] = true;   // confirmed 118, inside the tap: ignored
    h.runUntil(119);
    h.in.btn[0] = false;  // confirmed 124
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectTap(h.sink.calls, 0, Key::K1, 105);
    h.in.btn[0] = true;  // confirmed 1005
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectTap(h.sink.calls, 2, Key::K1, 1005);
}

// FR-20, FR-37: releasing the button while its single tap is deferred changes nothing.
void test_release_during_deferred_single_tap() {
    Harness h(fastDebounce());
    h.runUntil(100);
    h.in.btn[0] = true;   // confirmed 105, tap 105 / 130
    h.runUntil(106);
    h.in.btn[0] = false;  // confirmed 111
    h.runUntil(140);
    h.in.btn[0] = true;   // confirmed 145: deferred to 130 + REPEAT = 180
    h.runUntil(150);
    h.in.btn[0] = false;  // confirmed 155, inside the deferral
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectTap(h.sink.calls, 2, Key::K1, 130 + REPEAT);
}

// FR-51, FR-52 (mirrors AT-14): 100 bouncy presses give exactly 100 downs and 100 ups.
void test_bouncy_presses_counted_exactly() {
    Harness h;
    h.runUntil(10);
    for (int i = 0; i < 100; ++i) {
        for (int b = 0; b < 10; ++b) {  // 10 ms of bounce, toggling every 1 ms
            h.in.btn[0] = (b % 2 == 0);
            h.tick();
        }
        h.in.btn[0] = true;
        h.runFor(60);
        for (int b = 0; b < 10; ++b) {
            h.in.btn[0] = (b % 2 != 0);
            h.tick();
        }
        h.in.btn[0] = false;
        h.runFor(60);
    }
    TEST_ASSERT_EQUAL_size_t(100, h.sink.count(Op::Down, Key::K1));
    TEST_ASSERT_EQUAL_size_t(100, h.sink.count(Op::Up, Key::K1));
}

// FR-06 / data-model §5: the core emits whatever the link state; the sink drops.
void test_presses_emitted_while_waiting() {
    Harness h;
    h.link = LinkState::Waiting;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(200);
    h.in.btn[0] = false;
    h.runUntil(300);
    TEST_ASSERT_EQUAL_size_t(1, h.sink.count(Op::Down, Key::K1));
    TEST_ASSERT_EQUAL_size_t(1, h.sink.count(Op::Up, Key::K1));
}

}  // namespace

void run_single_mode_tests() {
    RUN_TEST(test_press_sends_one_tap);
    RUN_TEST(test_ten_second_hold_gives_one_tap);
    RUN_TEST(test_early_release_changes_nothing);
    RUN_TEST(test_two_keys_tap_independently);
    RUN_TEST(test_button_held_at_boot_is_ignored_until_released);
    RUN_TEST(test_single_after_single_is_deferred);
    RUN_TEST(test_single_after_repeat_gap_starts_at_once);
    RUN_TEST(test_press_during_single_tap_ignored);
    RUN_TEST(test_release_during_deferred_single_tap);
    RUN_TEST(test_bouncy_presses_counted_exactly);
    RUN_TEST(test_presses_emitted_while_waiting);
}
