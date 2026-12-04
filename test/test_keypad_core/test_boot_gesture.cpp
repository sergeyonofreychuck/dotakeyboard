// Boot pairing-reset gesture tests (NFR-08): FR-08, FR-43, FR-60; data-model.md §7.
#include <unity.h>

#include "harness.h"

using namespace fake;
using kp::LinkState;

namespace {

constexpr Ms RESET = cfg::PAIRING_RESET_HOLD_MS;

struct GestureHarness : Harness {
    GestureHarness() {
        link = LinkState::Waiting;
        in.btn[0] = true;
        in.btn[1] = true;
    }
};

std::size_t keyCalls(const RecordingSink& s) { return s.count(Op::Down) + s.count(Op::Up); }

// FR-08: both held from boot -> exactly one clearBonds, on the tick 3000 ms after boot.
void test_both_held_fires_once_at_hold_time() {
    GestureHarness h;
    h.runUntil(RESET);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.count(Op::ClearBonds));
    h.tick();  // t = 3000
    TEST_ASSERT_EQUAL_size_t(1, h.sink.count(Op::ClearBonds));
    TEST_ASSERT_EQUAL_UINT32(RESET, h.sink.last().t);
    h.runUntil(10000);
    TEST_ASSERT_EQUAL_size_t(1, h.sink.count(Op::ClearBonds));
    TEST_ASSERT_EQUAL_size_t(1, h.log.gestures.size());
    TEST_ASSERT_TRUE(h.log.gestures[0]);
}

// FR-08: either button released (debounced) at 2999 ms -> never fires, bonds kept.
void test_release_before_hold_time_aborts() {
    for (int b = 0; b < 2; ++b) {
        GestureHarness h;
        h.runUntil(RESET - 1 - DEB);  // debounced release at 2999
        h.in.btn[b] = false;
        h.runUntil(10000);
        TEST_ASSERT_EQUAL_size_t(0, h.sink.count(Op::ClearBonds));
        TEST_ASSERT_EQUAL_size_t(1, h.log.gestures.size());
        TEST_ASSERT_FALSE(h.log.gestures[0]);  // FR-60: "GEST aborted"
    }
}

// Only one button at boot -> nothing.
void test_one_button_at_boot_does_nothing() {
    Harness h;
    h.link = LinkState::Waiting;
    h.in.btn[1] = true;
    h.runUntil(10000);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.count(Op::ClearBonds));
    TEST_ASSERT_EQUAL_size_t(0, h.log.gestures.size());
}

// Both pressed at 100 ms instead of at boot -> nothing.
void test_both_pressed_after_boot_does_nothing() {
    Harness h;
    h.link = LinkState::Waiting;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.in.btn[1] = true;
    h.runUntil(10000);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.count(Op::ClearBonds));
}

// FR-08: no key events during or after the gesture until each button is pressed again.
void test_no_key_events_until_pressed_again() {
    GestureHarness h;
    h.runUntil(5000);
    h.in.btn[0] = false;
    h.in.btn[1] = false;
    h.runUntil(6000);
    TEST_ASSERT_EQUAL_size_t(0, keyCalls(h.sink));
    h.in.btn[1] = true;  // confirmed 6025: one single tap (FR-20, D21)
    h.runUntil(6100);
    TEST_ASSERT_EQUAL_size_t(2, keyCalls(h.sink));
    const Call& down = h.sink.calls[h.sink.calls.size() - 2];
    TEST_ASSERT_TRUE(down.op == Op::Down);
    TEST_ASSERT_TRUE(down.key == kp::Key::K2);
    TEST_ASSERT_EQUAL_UINT32(6000 + DEB, down.t);
    TEST_ASSERT_TRUE(h.sink.last().op == Op::Up);
    TEST_ASSERT_TRUE(h.sink.last().key == kp::Key::K2);
    TEST_ASSERT_EQUAL_UINT32(6000 + DEB + HOLD, h.sink.last().t);
}

// FR-08, FR-43: fast blink from the firing tick even while the link is still Waiting; it
// stops once the link reaches Ready.
void test_status_led_fast_after_firing() {
    GestureHarness h;
    h.runUntil(RESET);
    h.tick();  // t = 3000: fires, pattern restarts ON
    TEST_ASSERT_TRUE(h.out.statusLed);
    h.runUntil(RESET + cfg::STATUS_FAST_HALF_MS);  // last tick at 3124
    TEST_ASSERT_TRUE(h.out.statusLed);
    h.tick();  // 3125
    TEST_ASSERT_FALSE(h.out.statusLed);
    h.runUntil(RESET + 2 * cfg::STATUS_FAST_HALF_MS);
    h.tick();  // 3250
    TEST_ASSERT_TRUE(h.out.statusLed);

    h.link = LinkState::Ready;  // latch cleared
    h.runUntil(4000);
    TEST_ASSERT_TRUE(h.out.statusLed);
    h.link = LinkState::Waiting;  // back to slow blink, not fast
    h.tick();                     // t = 4000, new pattern ON
    h.runUntil(4000 + cfg::STATUS_FAST_HALF_MS + 1);  // 4125: fast would be OFF
    TEST_ASSERT_TRUE(h.out.statusLed);
    h.runUntil(4000 + cfg::STATUS_SLOW_HALF_MS + 1);  // 4500: slow is OFF
    TEST_ASSERT_FALSE(h.out.statusLed);
}

}  // namespace

void run_boot_gesture_tests() {
    RUN_TEST(test_both_held_fires_once_at_hold_time);
    RUN_TEST(test_release_before_hold_time_aborts);
    RUN_TEST(test_one_button_at_boot_does_nothing);
    RUN_TEST(test_both_pressed_after_boot_does_nothing);
    RUN_TEST(test_no_key_events_until_pressed_again);
    RUN_TEST(test_status_led_fast_after_firing);
}
