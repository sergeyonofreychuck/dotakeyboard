// DotaKeypad: the single source of every pin, timing, name, radio setting and log level
// (NFR-07, Constitution VI). Other files use these names, never literals.
// Contract: specs/001-ble-two-key-keypad/contracts/config.md
#pragma once

#include <cstdint>

#ifdef ARDUINO
#include <esp_bt.h>  // ESP_PWR_LVL_P9 (FR-05)
#endif

// FR-60: compile-time log level, 0 = ERROR, 1 = WARN, 2 = INFO (default), 3 = DEBUG.
#ifndef LOG_LEVEL
#define LOG_LEVEL 2
#endif

namespace cfg {

// ---- Pins (requirements §2.3). Inputs INPUT_PULLUP, active LOW; outputs active HIGH. ----
constexpr uint8_t PIN_BTN_1 = 32;         // §2.3, FR-10 key "1"
constexpr uint8_t PIN_BTN_2 = 33;         // §2.3, FR-10 key "2"
constexpr uint8_t PIN_SW_DOUBLE_1 = 25;   // §2.3, FR-21 double-tap switch for key 1
constexpr uint8_t PIN_SW_DOUBLE_2 = 26;   // §2.3, FR-21 double-tap switch for key 2
constexpr uint8_t PIN_LED_DOUBLE_1 = 18;  // §2.3, FR-40 mode LED key 1
constexpr uint8_t PIN_LED_DOUBLE_2 = 19;  // §2.3, FR-40 mode LED key 2
constexpr uint8_t PIN_LED_STATUS = 21;    // §2.3, FR-43 Bluetooth status LED
constexpr uint8_t PIN_LED_BOARD = 2;      // §2.3, FR-43 on-board LED mirrors LED_STATUS

// ---- Timings (ms) ----
constexpr uint32_t DEBOUNCE_MS = 25;             // FR-51
constexpr uint32_t TAP_HOLD_MS = 25;             // FR-31, FR-20, D18, D21: hold of every tap, single and double
constexpr uint32_t DOUBLE_GAP_MIN_MS = 75;       // FR-32, D20 key-down to key-down, inclusive
constexpr uint32_t DOUBLE_GAP_MAX_MS = 100;      // FR-32, D18 key-down to key-down, inclusive
constexpr uint32_t DOUBLE_REPEAT_GAP_MS = 50;    // FR-37, D19, D21 last key-up of a sequence to next first key-down, both modes
constexpr uint32_t PAIRING_RESET_HOLD_MS = 3000; // FR-08
constexpr uint32_t STATUS_FAST_HALF_MS = 125;    // FR-43 pairing, 4 Hz
constexpr uint32_t STATUS_SLOW_HALF_MS = 500;    // FR-43 waiting, 1 Hz
constexpr uint32_t INPUT_PERIOD_MS = 1;          // NFR-03 (≤ 2 ms required)

// ---- Identity ----
constexpr const char DEVICE_NAME[] = "DotaKeypad";  // FR-02
constexpr const char MANUFACTURER[] = "DIY";        // FR-02
constexpr const char FW_VERSION[] = "0.1.0";        // FR-60 boot banner

// ---- Radio (FR-05, FR-09, NFR-12) ----
#ifdef ARDUINO
constexpr esp_power_level_t TX_POWER_LEVEL = ESP_PWR_LVL_P9;  // FR-05: +9 dBm, never lowered
#endif
constexpr uint16_t CONN_INTERVAL_UNITS = 6;     // FR-09: 6 × 1.25 ms = 7.5 ms
constexpr uint16_t CONN_LATENCY = 0;            // FR-09: slave latency 0
constexpr uint16_t CONN_TIMEOUT_UNITS = 300;    // FR-09: 300 × 10 ms = 3000 ms
constexpr uint8_t CONN_MAX_REREQUESTS = 3;      // FR-09: re-requests per connection
constexpr uint16_t ADV_INTERVAL_MIN_UNITS = 32; // NFR-12: 32 × 0.625 ms = 20 ms
constexpr uint16_t ADV_INTERVAL_MAX_UNITS = 48; // NFR-12: 48 × 0.625 ms = 30 ms
constexpr uint32_t CPU_FREQ_MHZ = 240;          // NFR-12

// Research R9 (spike S5): re-send the current report on a raw press after idle.
constexpr bool WAKE_ON_RAW_PRESS = false;

// ---- Compile-time checks (contracts/config.md) ----
static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS, "FR-31/FR-32: taps must not overlap");
static_assert(DOUBLE_GAP_MIN_MS <= DOUBLE_GAP_MAX_MS, "FR-32: gap range is empty");
static_assert(INPUT_PERIOD_MS <= 2, "NFR-03: inputs must be sampled at least every 2 ms");
static_assert(sizeof(DEVICE_NAME) - 1 <= 29, "FR-02: name must fit the scan response");

// §2.4: strapping (0, 5, 12, 15), flash (6–11) and UART0 (1, 3) pins are forbidden.
constexpr bool pinAllowed(uint8_t p) {
    return !(p == 0 || p == 1 || p == 3 || p == 5 || (p >= 6 && p <= 11) || p == 12 ||
             p == 15);
}
// §2.4: GPIO 34–39 are input-only without pull-ups, so never buttons or switches.
constexpr bool inputPinAllowed(uint8_t p) { return pinAllowed(p) && !(p >= 34 && p <= 39); }

static_assert(inputPinAllowed(PIN_BTN_1), "§2.4: PIN_BTN_1 not allowed");
static_assert(inputPinAllowed(PIN_BTN_2), "§2.4: PIN_BTN_2 not allowed");
static_assert(inputPinAllowed(PIN_SW_DOUBLE_1), "§2.4: PIN_SW_DOUBLE_1 not allowed");
static_assert(inputPinAllowed(PIN_SW_DOUBLE_2), "§2.4: PIN_SW_DOUBLE_2 not allowed");
static_assert(pinAllowed(PIN_LED_DOUBLE_1), "§2.4: PIN_LED_DOUBLE_1 not allowed");
static_assert(pinAllowed(PIN_LED_DOUBLE_2), "§2.4: PIN_LED_DOUBLE_2 not allowed");
static_assert(pinAllowed(PIN_LED_STATUS), "§2.4: PIN_LED_STATUS not allowed");
static_assert(pinAllowed(PIN_LED_BOARD), "§2.4: PIN_LED_BOARD not allowed");

// §2.3, FR-50: buttons and switches short their pin to GND. If an input pin were also an
// LED output, setup() would drive it HIGH (FR-42 inits outputs first) into a closed contact
// and could damage the GPIO, so every pin must be distinct.
constexpr uint8_t ALL_PINS[] = {PIN_BTN_1,        PIN_BTN_2,        PIN_SW_DOUBLE_1,
                                PIN_SW_DOUBLE_2,  PIN_LED_DOUBLE_1, PIN_LED_DOUBLE_2,
                                PIN_LED_STATUS,   PIN_LED_BOARD};
constexpr bool pinsDistinct() {
    for (unsigned i = 0; i < sizeof(ALL_PINS); ++i)
        for (unsigned j = i + 1; j < sizeof(ALL_PINS); ++j)
            if (ALL_PINS[i] == ALL_PINS[j]) return false;
    return true;
}
static_assert(pinsDistinct(), "§2.3: a pin is used twice (input shorted to an output?)");

}  // namespace cfg
