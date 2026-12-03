// Single-mode tests (NFR-08): FR-20, FR-11, FR-08 (held at boot), FR-51/FR-52, FR-06,
// NFR-01.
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

// FR-20, NFR-01: the HidSink call happens on the tick the debounce completes.
void test_press_and_release_emit_down_and_up() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(100 + DEB);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.calls.size());
    h.tick();  // t = 125
    TEST_ASSERT_EQUAL_size_t(1, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 100 + DEB);

    h.runUntil(200);
    h.in.btn[0] = false;
    h.runUntil(400);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    expectCall(h.sink.calls[1], Op::Up, Key::K1, Mode::Single, 200 + DEB);
}

// FR-20: the core never generates repeats; autorepeat belongs to the host.
void test_long_hold_gives_no_repeats() {
    Harness h;
    h.runUntil(100);
    h.in.btn[1] = true;
    h.runUntil(5200);
    TEST_ASSERT_EQUAL_size_t(1, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K2, Mode::Single, 100 + DEB);
}

// FR-11: both keys may be down together, in order.
void test_two_keys_overlap() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(200);
    h.in.btn[1] = true;
    h.runUntil(300);
    h.in.btn[1] = false;
    h.runUntil(400);
    h.in.btn[0] = false;
    h.runUntil(500);
    TEST_ASSERT_EQUAL_size_t(4, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 100 + DEB);
    expectCall(h.sink.calls[1], Op::Down, Key::K2, Mode::Single, 200 + DEB);
    expectCall(h.sink.calls[2], Op::Up, Key::K2, Mode::Single, 300 + DEB);
    expectCall(h.sink.calls[3], Op::Up, Key::K1, Mode::Single, 400 + DEB);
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
    TEST_ASSERT_EQUAL_size_t(1, h.sink.calls.size());
    expectCall(h.sink.calls[0], Op::Down, Key::K1, Mode::Single, 1500 + DEB);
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
    RUN_TEST(test_press_and_release_emit_down_and_up);
    RUN_TEST(test_long_hold_gives_no_repeats);
    RUN_TEST(test_two_keys_overlap);
    RUN_TEST(test_button_held_at_boot_is_ignored_until_released);
    RUN_TEST(test_bouncy_presses_counted_exactly);
    RUN_TEST(test_presses_emitted_while_waiting);
}
