// LED tests (NFR-08): mode LEDs FR-40..FR-42, FR-52, FR-60 (switch log); status LED FR-43.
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

// Checks statusLed on every tick of [from, to) against a blink pattern that started at
// `phase` with half period `half` (half == 0: steady on).
void expectPattern(Harness& h, Ms from, Ms to, Ms phase, Ms half) {
    h.runUntil(from);
    for (Ms t = from; t != to; ++t) {
        h.tick();
        bool expected = half == 0 ? true : ((t - phase) / half) % 2 == 0;
        if (h.out.statusLed != expected) {
            TEST_FAIL_MESSAGE("status LED pattern mismatch");
            return;
        }
    }
}

// FR-43: Pairing 125/125, Waiting 500/500, Ready steady on; 3 full periods each.
void test_status_patterns() {
    {
        Harness h;
        h.link = LinkState::Pairing;
        expectPattern(h, 0, 6 * cfg::STATUS_FAST_HALF_MS, 0, cfg::STATUS_FAST_HALF_MS);
    }
    {
        Harness h;
        h.link = LinkState::Waiting;
        expectPattern(h, 0, 6 * cfg::STATUS_SLOW_HALF_MS, 0, cfg::STATUS_SLOW_HALF_MS);
    }
    {
        Harness h;
        h.link = LinkState::Ready;
        expectPattern(h, 0, 3000, 0, 0);
    }
}

// FR-43: on a link change the LED is ON in the same tick and the new pattern starts there.
void test_status_change_restarts_pattern() {
    Harness h;
    h.link = LinkState::Waiting;
    h.runUntil(700);  // slow pattern is OFF at 700
    TEST_ASSERT_FALSE(h.out.statusLed);
    h.link = LinkState::Pairing;
    expectPattern(h, 700, 700 + 6 * cfg::STATUS_FAST_HALF_MS, 700, cfg::STATUS_FAST_HALF_MS);
    h.link = LinkState::Ready;
    expectPattern(h, h.now(), h.now() + 500, 0, 0);
    h.link = LinkState::Waiting;
    Ms p = h.now();
    expectPattern(h, p, p + 6 * cfg::STATUS_SLOW_HALF_MS, p, cfg::STATUS_SLOW_HALF_MS);
}

// FR-43: the status pattern does not depend on the switches.
void test_status_independent_of_switches() {
    Harness h;
    h.link = LinkState::Waiting;
    for (Ms t = 0; t < 3000; ++t) {
        h.in.sw[0] = (t / 300) % 2 == 0;
        h.in.sw[1] = (t / 170) % 2 == 0;
        h.tick();
        bool expected = (t / cfg::STATUS_SLOW_HALF_MS) % 2 == 0;
        if (h.out.statusLed != expected) {
            TEST_FAIL_MESSAGE("switches changed the status pattern");
            return;
        }
    }
}

}  // namespace

void run_led_tests() {
    RUN_TEST(test_mode_leds_follow_switches_in_every_link_state);
    RUN_TEST(test_first_tick_reflects_switches);
    RUN_TEST(test_switch_glitch_ignored);
    RUN_TEST(test_change_reflected_after_debounce);
    RUN_TEST(test_switch_changes_logged_once);
    RUN_TEST(test_status_patterns);
    RUN_TEST(test_status_change_restarts_pattern);
    RUN_TEST(test_status_independent_of_switches);
}
