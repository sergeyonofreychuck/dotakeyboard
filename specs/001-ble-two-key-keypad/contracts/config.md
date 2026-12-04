# Contract: `include/config.h`

**Covers**: NFR-07, Constitution Principle VI. This is the only place for pins, timings, names,
TX power and log level. Other files use these names, never literals.

| Name | Value | Unit | Requirement |
|---|---|---|---|
| `PIN_BTN_1` | 32 | GPIO | §2.3 |
| `PIN_BTN_2` | 33 | GPIO | §2.3 |
| `PIN_SW_DOUBLE_1` | 25 | GPIO | §2.3 |
| `PIN_SW_DOUBLE_2` | 26 | GPIO | §2.3 |
| `PIN_LED_DOUBLE_1` | 18 | GPIO | §2.3 |
| `PIN_LED_DOUBLE_2` | 19 | GPIO | §2.3 |
| `PIN_LED_STATUS` | 21 | GPIO | §2.3, FR-43 |
| `PIN_LED_BOARD` | 2 | GPIO | §2.3, FR-43 |
| `DEBOUNCE_MS` | 25 | ms | FR-51 |
| `TAP_HOLD_MS` | 25 | ms | FR-31, D18; also the single-tap hold (FR-20, D21) |
| `DOUBLE_GAP_MIN_MS` | 75 | ms | FR-32, D20 |
| `DOUBLE_GAP_MAX_MS` | 100 | ms | FR-32, D18 |
| `DOUBLE_REPEAT_GAP_MS` | 50 | ms | FR-37, D19, D21 (last key-up of a sequence → first key-down of the next, same button, single or double; name kept) |
| `PAIRING_RESET_HOLD_MS` | 3000 | ms | FR-08 |
| `STATUS_FAST_HALF_MS` | 125 | ms | FR-43 (4 Hz) |
| `STATUS_SLOW_HALF_MS` | 500 | ms | FR-43 (1 Hz) |
| `INPUT_PERIOD_MS` | 1 | ms | NFR-03 (≤ 2) |
| `DEVICE_NAME` | `"DotaKeypad"` | — | FR-02 |
| `MANUFACTURER` | `"DIY"` | — | FR-02 |
| `TX_POWER_LEVEL` | `ESP_PWR_LVL_P9` | enum | FR-05 |
| `CONN_INTERVAL_UNITS` | 6 | 1.25 ms | FR-09 |
| `CONN_LATENCY` | 0 | events | FR-09 |
| `CONN_TIMEOUT_UNITS` | 300 | 10 ms | FR-09 |
| `CONN_MAX_REREQUESTS` | 3 | count | FR-09 |
| `ADV_INTERVAL_MIN_UNITS` / `_MAX_` | 32 / 48 | 0.625 ms | NFR-12 (20–30 ms) |
| `CPU_FREQ_MHZ` | 240 | MHz | NFR-12 |
| `FW_VERSION` | `"0.1.0"` | — | FR-60 |
| `LOG_LEVEL` | build flag, default 2 (INFO) | — | FR-60 |
| `WAKE_ON_RAW_PRESS` | `false` until spike S5 says otherwise | bool | research R9 |

**Compile-time checks** (`static_assert` in `config.h`):
- `TAP_HOLD_MS < DOUBLE_GAP_MIN_MS <= DOUBLE_GAP_MAX_MS`
- `INPUT_PERIOD_MS <= 2`
- `sizeof(DEVICE_NAME) - 1 <= 29`
- No pin is in {0, 1, 3, 5, 6–11, 12, 15}. No input pin is in 34–39 (§2.4).

The connection, advertising and TX constants reach the vendored library only through its
patched API, called from `src/radio.cpp` before `begin()`: `setTxPowerLevel(TX_POWER_LEVEL)`,
`setLinkPolicy(CONN_INTERVAL_UNITS, CONN_LATENCY, CONN_TIMEOUT_UNITS, CONN_MAX_REREQUESTS)` and
`setAdvertisingInterval(ADV_INTERVAL_MIN_UNITS, ADV_INTERVAL_MAX_UNITS)` (patches P2 and P5).
The library keeps no private copy of them and no hard-coded radio number.
