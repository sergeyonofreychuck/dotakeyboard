// LED tests (NFR-08): mode LEDs FR-40..FR-42, FR-52, FR-60 (switch log).
// Status-LED tests (FR-43) are added by T044.
#include <unity.h>

#include "harness.h"

using namespace fake;
using kp::LinkState;

namespace {

// FR-41: modeLed[n] == debounced sw[n] in every link state.
void test_mode_leds_follow_switches_in_every_link_state() {
    const LinkState states[] = {LinkState::Pairing, LinkState::Waiting, LinkState::Ready};
    for (LinkState s : states) {
        Harness h;
        h.link = s;
        h.in.sw[0] = true;
        h.in.sw[1] = false;
        h.runUntil(50);
        TEST_ASSERT_TRUE(h.out.modeLed[0]);
        TEST_ASSERT_FALSE(h.out.modeLed[1]);
        h.in.sw[0] = false;
        h.in.sw[1] = true;
        h.runUntil(200);
        TEST_ASSERT_FALSE(h.out.modeLed[0]);
        TEST_ASSERT_TRUE(h.out.modeLed[1]);
    }
}

// FR-42: the first tick already shows the first switch sample.
void test_first_tick_reflects_switches() {
    Harness h;
    h.in.sw[1] = true;
    h.tick();
    TEST_ASSERT_FALSE(h.out.modeLed[0]);
    TEST_ASSERT_TRUE(h.out.modeLed[1]);
}

// FR-52: a 20 ms glitch does not change the LED, and is not logged.
void test_switch_glitch_ignored() {
    Harness h;
    h.runUntil(100);
    h.in.sw[0] = true;
    for (int i = 0; i < 20; ++i) {
        h.tick();
        TEST_ASSERT_FALSE(h.out.modeLed[0]);
    }
    h.in.sw[0] = false;
    h.runUntil(300);
    TEST_ASSERT_FALSE(h.out.modeLed[0]);
    TEST_ASSERT_EQUAL_size_t(0, h.log.switches.size());
}

// FR-40, FR-41: a confirmed change shows within DEBOUNCE_MS (25 <= 50 ms) of the raw change.
void test_change_reflected_after_debounce() {
    Harness h;
    h.runUntil(100);
    h.in.sw[0] = true;
    h.runUntil(100 + DEB);
    TEST_ASSERT_FALSE(h.out.modeLed[0]);
    h.tick();  // t = 125
    TEST_ASSERT_TRUE(h.out.modeLed[0]);
    TEST_ASSERT_TRUE(DEB <= 50);
}

// FR-60: each debounced switch change is logged exactly once.
void test_switch_changes_logged_once() {
    Harness h;
    h.runUntil(100);
    h.in.sw[1] = true;
    h.runUntil(300);
    h.in.sw[1] = false;
    h.runUntil(500);
    TEST_ASSERT_EQUAL_size_t(2, h.log.switches.size());
    TEST_ASSERT_EQUAL_UINT8(1, h.log.switches[0].first);
    TEST_ASSERT_TRUE(h.log.switches[0].second);
    TEST_ASSERT_EQUAL_UINT8(1, h.log.switches[1].first);
    TEST_ASSERT_FALSE(h.log.switches[1].second);
}

}  // namespace

void run_led_tests() {
    RUN_TEST(test_mode_leds_follow_switches_in_every_link_state);
    RUN_TEST(test_first_tick_reflects_switches);
    RUN_TEST(test_switch_glitch_ignored);
    RUN_TEST(test_change_reflected_after_debounce);
    RUN_TEST(test_switch_changes_logged_once);
}
