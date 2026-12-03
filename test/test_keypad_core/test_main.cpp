// Unity runner for keypad_core (NFR-08: tests for FR-08, FR-11, FR-20–FR-36, FR-41, FR-43,
// FR-51–FR-52). Each test file defines one strong run_*_tests(); the weak empty stubs below
// keep the runner linking before a file exists, so this file never needs editing again.
#include <unity.h>

void setUp() {}
void tearDown() {}

__attribute__((weak)) void run_debouncer_tests() {}
__attribute__((weak)) void run_single_mode_tests() {}
__attribute__((weak)) void run_double_tap_tests() {}
__attribute__((weak)) void run_gap_source_tests() {}
__attribute__((weak)) void run_led_tests() {}
__attribute__((weak)) void run_link_loss_tests() {}
__attribute__((weak)) void run_boot_gesture_tests() {}

int main() {
    UNITY_BEGIN();
    run_debouncer_tests();
    run_single_mode_tests();
    run_double_tap_tests();
    run_gap_source_tests();
    run_led_tests();
    run_link_loss_tests();
    run_boot_gesture_tests();
    return UNITY_END();
}
