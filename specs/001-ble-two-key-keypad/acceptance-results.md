# Acceptance results: BLE Two-Key Keypad

Procedures and pass criteria: `requirements.md` §5 (AT-01 to AT-23). Tasks: T024, T034,
T042, T049, T051, T052, T057, T073–T075 (D18), T082 (D19), T089 (D20), T099–T102 (D21).
Logs: [logs/](logs/).

**Status values**: **PASS** = the AT procedure was run as written and every criterion was met.
**PARTIAL** = evidence exists for part of the criteria or from a related run; the AT still has
to be run as written. **OPEN** = not run yet. **FAIL** = run and a criterion was not met.

**D18 (2026-12-04)**: the double-tap gap is [50, 100] ms and the tap hold 25 ms. AT-06, AT-08
and AT-15 results recorded before D18 do not count. On Windows the host-side timing of AT-06
and AT-15 is excepted (known limitation KL1, requirements §8.3); the character counts and the
device-log checks stay binding there.

**D19 (2026-12-04)**: at least 50 ms key-up between two double taps of the same button
(FR-37); an early press is deferred, not dropped. New AT-22 (Linux) checks that fast repeated
presses always give an even number of characters.

**D20 (2026-12-04)**: the gap is [75, 100] ms (hold 25 ms), so the key is up for at least
50 ms between the two taps. Cause: on Linux a complete, on-time double tap with a 30 ms key-up
lost a tap on the host ([log](logs/d20-linux-btn2-lost-tap.log)). AT-06, AT-08, AT-15 and
AT-22 results recorded before D20 do not count; they run on the D20 build (T084). The D20 retest (T089) still lost a tap, with a 70 ms key-up
([log](logs/d20-linux-btn2-check.log)); the issue is open in
[OI-001](../../open-issues/OI-001-lost-tap-in-double-tap-on-linux.md).

**D21 (2026-12-05)**: single mode works like a pedal: each press sends one tap (key-down, 25 ms
hold, key-up) at the confirmed press, however long the button is held, with at least 50 ms
key-up between two taps or double taps of the same button (FR-20–FR-22, FR-37). AT-04, AT-05,
AT-09, AT-10, AT-13 and AT-14 results recorded before D21 (when single mode mirrored the button)
do not count; AT-05, AT-09, AT-10 and AT-13 were reworded. New AT-23 (Linux) checks fast single
taps. They run on the T093 build (T099–T102).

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
| AT-01 | FR-01–FR-03 | **PASS** | — | Windows, P6 build, 2026-12-04: removed and re-paired through Settings → Bluetooth & devices; listed as `DotaKeypad`, no passkey (Just Works), typing works, `LED_STATUS` steady after pairing. |
| AT-02 | FR-01–FR-03 | — | **PASS** | 2026-12-03: `bluetoothctl` pair/trust/connect with the full firmware after Linux forgot the device; presses reach the text editor ([log](logs/t041-linux-s6b.log), fresh pairing at 356 s). |
| AT-03 | FR-04, NFR-06 | **PASS** | PARTIAL | Windows, P6 build: board unplugged and plugged in with the host on; reconnected and authenticated 2.9 s after power-on, no user action; first press typed normally ([log](logs/at03-windows.log); lines partly garbled by UltiMaker Cura reading the port). Linux: reconnects 0.4–0.7 s after a reset; real power cycle not done. |
| AT-04 | FR-20 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, `d36737b`: 20 × `1` then 20 × `2`; the board logged exactly 20 + 20 key-downs ([log](logs/at-windows-d36737b.log)). Linux: single-mode typing works; exact count not done. |
| AT-05 | FR-20, FR-31 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, `d36737b`: `BTN_1` held 1.96 s (logged), host autorepeat while held, stopped at release. |
| AT-06 | FR-30–FR-32, NFR-02 | OPEN (re-run, D20) | OPEN (re-run, D20) | **Superseded by D18 and D20 (gap [75, 100] ms, hold 25 ms); re-run in T073 on the T084 build.** Earlier result, against [100, 250] / hold 40: PASS on both (Windows under D15). Linux, D17 build, 2026-12-04, 50 presses ~3 s apart (1.9–4.0 s): keytest 100 down / 100 up; host intervals 96–248 ms, mean 180.0, sd 43.9, 0 outside [85, 265], 3 of 100 holds outside 40 ± 15. Device ([log](logs/at06-linux-d17.log)): 50 sequences, gaps 102–249 ms (mean 180.0, sd 43.2), every hold 40 ms, latency 0 ms. Host and board agree, so the Windows tap-1 delay below is on the Windows side. Windows, D17 build `e29d2e1`, 2026-12-04, 50 presses ≥ 2.2 s apart: keytest 100 down / 100 up, so exactly 2 characters per press. Binding device side ([log](logs/at06-windows-d17.log)): 50 sequences, every gap in [100, 250] (103–249 ms, mean 181.6, sd 44.2), every hold 39–40 ms, latency ≤ 1 ms, link stayed 7.5 ms / 0. Host (keytest, an **old copy** of the page still using the [185, 415] window): intervals 37.6–232.6 ms, mean 116.6, sd 46.8; 49 of 100 holds outside 40 ± 15. **Open observation:** host intervals average 65 ms shorter than the board's (7.5 ms in the earlier [200, 400] run), and about one hold per press is out of range, consistent with tap 1's down and up reaching the browser late and together after the ≥ 1 s pause. This is systematic, not occasional; D15 still passes AT-06, but the cause is not known. Run 2 (same day, current keytest page, presses 1.8–6 s apart): keytest 100 down / 100 up; host intervals 29.1–240 ms, mean 125.0, sd 50.7, 11 outside [85, 265], 43 of 100 holds outside 40 ± 15. Device ([log](logs/at06-windows-d17-run2.log)): 50 sequences, gaps 100–243 ms (mean 180.4, sd 44.0), every hold 40 ms, latency 0 ms. Host intervals again average ~55 ms shorter than the board's. Comparing extremes, the earlier [200, 400] run had the same up-to-~60 ms delay (host min 142.8 vs device min 204) but rarely (mean −7.5 ms); with the shorter gap it affects most presses. Run 3 (keytest rows only, no serial log, [rows](logs/at06-windows-d17-run3-keytest.tsv), presses ~2.6–4 s apart): in **all 50** pairs tap 1's down and up reach the browser together (hold 0.9–2.6 ms); tap 2 is normal (hold 23–53 ms, in 7.5 ms connection-interval steps). Host intervals 22.9–188.1 ms against the device's [100, 250], so tap 1 arrives ~62–77 ms late, after the board has already sent its key-up. The earlier [200, 400] run had presses ~1.7 s apart (median) and was mostly unaffected. Working explanation: after ~2 s without traffic the Windows side services the link late for the first report; see research R9 (2026-12-04 finding). Earlier result, against [200, 400]: PASS (D15), [log](logs/at06-windows-p6.log). |
| AT-07 | FR-33 | **PASS** | OPEN | Windows, P6 build: `BTN_1` held 3 s in double mode gave exactly `11`; the log shows one sequence (gap 200 ms, holds 40 ms) and no further key event while held. |
| AT-08 | FR-34 | OPEN (re-run, D20) | OPEN (re-run, D20) | **Procedure reworded by D18; re-run in T074 on both hosts on the T084 build (sequence 100–125 ms, D20).** Earlier result, before D18: PASS. Windows, P6 build: two quick presses gave exactly `11` (one logged sequence). An accidental triple press gave `1111`, correctly: the third press was confirmed 7 ms after the first sequence ended, so it started a new one; the second, inside the sequence, was ignored (FR-34, D3). |
| AT-09 | FR-11 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, P6 build: `2` held ~3 s (single), `11` double-tap sent while `2` stayed down in the report (log: K2 down 1370516, K1 sequence 1372598–1372863, K2 up 1373495). Notepad: `222…211`. The pair comes at the end, not among the `2`s, because Windows stops autorepeating `2` when another key is pressed and does not resume it while `2` is still held; host behaviour, same as a normal keyboard. No key stuck after release. |
| AT-10 | FR-21, FR-41 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, P6 build: `1` held 1.4 s in single mode (autorepeat), switch 1 turned ON: `I SW 1 on` and `I KEY 1 up` on the same tick (1509194), autorepeat stopped at once, `LED_DOUBLE_1` on; nothing sent afterwards while held or at release. |
| AT-11 | FR-35 | **PASS** | OPEN | Windows, P6 build: switch 1 turned OFF 97 ms after the press was confirmed (logged `SW 1 off`); the sequence finished in double mode (gap 348 ms) and nothing followed while the button stayed held. Notepad: exactly `11`. |
| AT-12 | FR-40–FR-42, FR-06 | OPEN | OPEN | Switch 2 LED followed the switch on toggling (Linux connected). Host Bluetooth off and resets in each position not done. |
| AT-13 | FR-07, FR-36 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, P6 build: `1` held (autorepeat), host Bluetooth off: `I BLE disconnected` and `I KEY release_all reason=link_lost` at 1632500; autorepeat stopped. The button was released while disconnected and nothing was sent (channel cancelled, FR-36). Bluetooth on: reconnected and authenticated at 1644212 with 7.5 ms / 0; `2` then typed normally, no stuck key. |
| AT-14 | FR-51, FR-52 | OPEN (re-run, D21) | OPEN (re-run, D21) | **Superseded by D21 (single mode sends one tap per press); re-run in T099–T101 on the T093 build.** Earlier result, before D21 (single mode mirrored the button): Windows **PASS**, Linux OPEN. Windows, P6 build: 1 + 155 quick taps (logged; gaps ≥ 141 ms, holds ≥ 81 ms, so no bounce doubles); Notepad shows exactly 156 × `1`. The run had 155 taps instead of 100. |
| AT-15 | NFR-04, FR-09 | OPEN (re-run, D20) | OPEN (re-run, D20) | **Superseded by D18 and D20; re-run in T075 (replaces T064) on the T084 build.** Earlier result, against [200, 400]: PASS. Windows, P6 build, 2026-12-04 ([log](logs/at21-15-windows.log)): switch 1 ON, 10 presses each after 34–398 s idle; Notepad shows exactly 10 × `11`; device gaps 202–388 ms (host intervals not measured; guidance under D15); no `CONN` line in ~16 min after connect, so latency stayed 0. Linux: no `CONN` line during idle (T041); the 10 × 30 s procedure is still to do. |
| AT-16 | FR-08, FR-43 | OPEN | **PASS** | 2026-12-03: both buttons held at power-up; `I GEST bonds_cleared` at 3099 ms, bonds 2 → 0, no key sent during the hold, fast blink; Linux's reconnects with the old bond were refused until it paired again, then steady on ([log](logs/at16-linux-gesture.log)). |
| AT-17 | FR-05 | OPEN | OPEN | TX readback +9 dBm on ADV, SCAN, DEFAULT and the connection (T041). Range test not done. |
| AT-18 | NFR-05 | OPEN | OPEN | 8 h soak. |
| AT-19 | FR-60 | PARTIAL | PARTIAL | Boot banner, `BLE`, `CONN`, `KEY` (with `tap=` and `t0=`), `SW` and `GEST` lines all seen with timestamps on 2026-12-03. Garbled lines (characters missing mid-line) were caused by UltiMaker Cura on the Mac opening the same serial port to look for 3D printers (seen with `lsof`); close Cura while capturing. Still to do: capture the log during AT-01 to AT-06 per host (T052). |
| AT-20 | FR-43 | PARTIAL | PARTIAL | Windows, P6 build: host Bluetooth off → `LED_STATUS` slow blink; on again → steady after the reconnect; `LED_BOARD` lit and blinked in sync with `LED_STATUS` throughout (user-confirmed). Linux: fast blink after the bond reset, steady on after pairing (AT-16). Still to do: fast blink before a first pairing on Windows, and the 1 s hold at power-up (device starts normally, bond kept) on both hosts. |
| AT-21 | NFR-12, FR-09 | **PASS** | PARTIAL | Windows, P6 build, 2026-12-04 ([log](logs/at21-15-windows.log)): boot `cpu=240MHz`, `modem_sleep=off (esp_bt_sleep_disable=ESP_ERR_NOT_SUPPORTED)`, TX P9; connected 3.5 s after boot at 7.5 ms / 0 / 3000 ms (granted = requested); then 5 min 5 s idle with no further log line at all, so no parameter change and latency 0 throughout; the only line containing "sleep" is the `modem_sleep=off` boot line. Linux: latency 0 through 219 s idle; a boot-to-5-min capture is still to do. |
| AT-22 | FR-37, FR-34, FR-30 | — | OPEN | New in D19; run in T082 on the T084 build (D20). Before D19, fast repeated presses on Linux sometimes gave an odd number of characters (research R13). |
| AT-23 | FR-20, FR-22, FR-37 | — | OPEN | New in D21; run in T102 on the T093 build. |

## Other checks

| Check | Result | Evidence |
|---|---|---|
| NFR-01 (report handed to the stack within 5 ms) | Before P6: the first key-down after each connection took 4–9 ms inside the library call (Linux 3 of 94; Windows `late 9ms (library call 9110us)` after a reboot), all other events 0 ms. Cause: NVS write in `ble_gatts_chr_updated()` for the other bonded host (research R1, P6). **After P6** (Windows): the first press after a reboot reconnect took 1 ms; 312 of 312 events 0–1 ms, no `late` line. Linux to confirm. | [Windows log](logs/at-windows-d36737b.log), [T030 log](logs/t030-windows-s5.log) |
| T051 keytest browsers | OPEN | |
| Static checks (`tools/check.sh`) | PASS | 2026-12-05, D21 build (T098) |
| `pio test -e native` | PASS, 67 tests | 2026-12-05, D21 build (T098) |
| `pio run -e esp32dev` | PASS, no warnings in `src/` or `lib/keypad_core` | 2026-12-05, D21 build (T098) |
