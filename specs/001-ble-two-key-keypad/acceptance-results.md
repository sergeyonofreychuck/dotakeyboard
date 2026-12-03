# Acceptance results: BLE Two-Key Keypad

Procedures and pass criteria: `requirements.md` §5 (AT-01 to AT-21). Tasks: T024, T034,
T042, T049, T051, T052, T057. Logs: [logs/](logs/).

**Status values**: **PASS** = the AT procedure was run as written and every criterion was met.
**PARTIAL** = evidence exists for part of the criteria or from a related run; the AT still has
to be run as written. **OPEN** = not run yet. **FAIL** = run and a criterion was not met.

## Build under test

| Item | Value |
|---|---|
| Firmware | `FW_VERSION` 0.1.0, branch `new_power`, commit `d36737b` (2026-12-03 Windows runs; the Linux runs used the same code before the T050 log changes). The final run in T057 records its own commit. |
| Board | ESP32-D0WD-V3 rev 3.1, BLE address `b0:a7:32:2f:95:be` |
| Library | HijelHID_BLEKeyboard 0.6.0 + P1, P4, P2, P3, P5 (reproduced from upstream in T054) |
| Hosts | Windows 11; Linux (BlueZ, `bluetoothctl`); macOS used only during the spike |

## Results

| AT | Requirement | Windows 11 | Linux | Evidence and notes |
|---|---|---|---|---|
| AT-01 | FR-01–FR-03 | PARTIAL | — | Paired with no passkey in the spike (T008) and again with the full firmware on 2026-12-03; typing works. Still to confirm: shown as a keyboard in Settings, `LED_STATUS` steady after pairing. |
| AT-02 | FR-01–FR-03 | — | **PASS** | 2026-12-03: `bluetoothctl` pair/trust/connect with the full firmware after Linux forgot the device; presses reach the text editor ([log](logs/t041-linux-s6b.log), fresh pairing at 356 s). |
| AT-03 | FR-04, NFR-06 | PARTIAL | PARTIAL | After a reset or reflash the bonded host reconnected and authenticated 3.0 s (Windows) and 0.4–0.7 s (Linux) after boot. Still to do: a real power cycle, and the first press after reconnect. |
| AT-04 | FR-20 | **PASS** | OPEN | Windows, `d36737b`: 20 × `1` then 20 × `2`; the board logged exactly 20 + 20 key-downs ([log](logs/at-windows-d36737b.log)). Linux: single-mode typing works; exact count not done. |
| AT-05 | FR-20 | **PASS** | OPEN | Windows, `d36737b`: `BTN_1` held 1.96 s (logged), host autorepeat while held, stopped at release. |
| AT-06 | FR-30–FR-32, NFR-02 | **PASS** (D15) | OPEN | Windows, P6 build, last of two runs of 50: Notepad/keytest 100 down / 100 up rows, so exactly 2 characters per press. Host: intervals vary 142.8–397.5 ms, mean 300.0, sd 62.4; 1 interval outside [185, 415] and 5 of 100 holds outside 40 ± 15, allowed as guidance under D15. Binding device side ([log](logs/at06-windows-p6.log)): every gap 204–393 ms, mean 307.5, sd 59.0, every hold exactly 40 ms, latency 0 ms. The host intervals average 7.5 ms shorter than the board's, so the first tap after a ≥ 1 s pause tends to reach the browser a little later than the second; not pursued (D15). |
| AT-07 | FR-33 | **PASS** | OPEN | Windows, P6 build: `BTN_1` held 3 s in double mode gave exactly `11`; the log shows one sequence (gap 200 ms, holds 40 ms) and no further key event while held. |
| AT-08 | FR-34 | **PASS** | OPEN | Windows, P6 build: two quick presses gave exactly `11` (one logged sequence). An accidental triple press gave `1111`, correctly: the third press was confirmed 7 ms after the first sequence ended, so it started a new one; the second, inside the sequence, was ignored (FR-34, D3). |
| AT-09 | FR-11 | **PASS** | OPEN | Windows, P6 build: `2` held ~3 s (single), `11` double-tap sent while `2` stayed down in the report (log: K2 down 1370516, K1 sequence 1372598–1372863, K2 up 1373495). Notepad: `222…211`. The pair comes at the end, not among the `2`s, because Windows stops autorepeating `2` when another key is pressed and does not resume it while `2` is still held; host behaviour, same as a normal keyboard. No key stuck after release. |
| AT-10 | FR-21, FR-41 | OPEN | OPEN | |
| AT-11 | FR-35 | **PASS** | OPEN | Windows, P6 build: switch 1 turned OFF 97 ms after the press was confirmed (logged `SW 1 off`); the sequence finished in double mode (gap 348 ms) and nothing followed while the button stayed held. Notepad: exactly `11`. |
| AT-12 | FR-40–FR-42, FR-06 | OPEN | OPEN | Switch 2 LED followed the switch on toggling (Linux connected). Host Bluetooth off and resets in each position not done. |
| AT-13 | FR-07, FR-36 | OPEN | OPEN | Every disconnect logged `I KEY release_all reason=link_lost`. The held-key procedure is not done. |
| AT-14 | FR-51, FR-52 | **PASS** | OPEN | Windows, P6 build: 1 + 155 quick taps (logged; gaps ≥ 141 ms, holds ≥ 81 ms, so no bounce doubles); Notepad shows exactly 156 × `1`. The run had 155 taps instead of 100. |
| AT-15 | NFR-04, FR-09 | PARTIAL | PARTIAL | No `CONN` line during idle on either host (T041, [Windows](logs/t041-windows-s6b.log), [Linux](logs/t041-linux-s6b.log)); first press after 10–209 s idle not lost on Windows (T030, single mode). Still to do: 10 × (30 s idle, double-tap) with keytest. |
| AT-16 | FR-08, FR-43 | OPEN | **PASS** | 2026-12-03: both buttons held at power-up; `I GEST bonds_cleared` at 3099 ms, bonds 2 → 0, no key sent during the hold, fast blink; Linux's reconnects with the old bond were refused until it paired again, then steady on ([log](logs/at16-linux-gesture.log)). |
| AT-17 | FR-05 | OPEN | OPEN | TX readback +9 dBm on ADV, SCAN, DEFAULT and the connection (T041). Range test not done. |
| AT-18 | NFR-05 | OPEN | OPEN | 8 h soak. |
| AT-19 | FR-60 | PARTIAL | PARTIAL | Boot banner, `BLE`, `CONN`, `KEY` (with `tap=` and `t0=`), `SW` and `GEST` lines all seen with timestamps on 2026-12-03. One garbled line seen right after the USB port re-enumerated (characters missing mid-line, USB-UART side). Still to do: capture the log during AT-01 to AT-06 per host (T052). |
| AT-20 | FR-43 | OPEN | PARTIAL | Linux: fast blink after the bond reset, steady on after pairing (AT-16). Still to do: slow blink with host Bluetooth off, the 1 s hold, `LED_BOARD` mirroring throughout. |
| AT-21 | NFR-12, FR-09 | PARTIAL | PARTIAL | CPU 240 MHz, `modem_sleep=off` is the only line with "sleep". Windows: latency 0 through ~20 min of use including an 8.4 min idle stretch ([log](logs/t030-windows-s5.log)). Linux: latency 0 through 219 s idle. Still to do: one boot-to-5-min-idle capture per host. |

## Other checks

| Check | Result | Evidence |
|---|---|---|
| NFR-01 (report handed to the stack within 5 ms) | Before P6: the first key-down after each connection took 4–9 ms inside the library call (Linux 3 of 94; Windows `late 9ms (library call 9110us)` after a reboot), all other events 0 ms. Cause: NVS write in `ble_gatts_chr_updated()` for the other bonded host (research R1, P6). **After P6** (Windows): the first press after a reboot reconnect took 1 ms; 312 of 312 events 0–1 ms, no `late` line. Linux to confirm. | [Windows log](logs/at-windows-d36737b.log), [T030 log](logs/t030-windows-s5.log) |
| T051 keytest browsers | OPEN | |
| Static checks (`tools/check.sh`) | PASS | 2026-12-03 |
| `pio test -e native` | PASS, 44 tests | 2026-12-03 |
| `pio run -e esp32dev` | PASS, no warnings in `src/` or `lib/keypad_core` | 2026-12-03 |
