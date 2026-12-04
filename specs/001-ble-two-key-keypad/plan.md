# Implementation Plan: BLE Two-Key Keypad

**Branch**: `new_power` (spec dir `001-ble-two-key-keypad`) | **Date**: 2026-12-02 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/001-ble-two-key-keypad/spec.md`, product source
`requirements.md` v1.4, constitution v1.0.0. Amended 2026-12-04 to `requirements.md` v1.6
(D17: double-tap gap 100–250 ms), constitution v1.0.1. Amended again 2026-12-04 to
`requirements.md` v1.7 (D18: gap 50–100 ms, tap hold 25 ms, known limitation KL1); see
[Amendment D18](#amendment-d18-design-impact). Amended again 2026-12-04 to `requirements.md`
v1.8 (D19: at least 50 ms key-up between two double taps, FR-37); see
[Amendment D19](#amendment-d19-design-impact). Amended again 2026-12-04 to `requirements.md`
v1.9 (D20: gap 75–100 ms); see [Amendment D20](#amendment-d20-design-impact). Amended again
2026-12-05 to `requirements.md` v1.10 (D21: single mode sends one tap per press, like a pedal;
new FR-22) and constitution v1.1.0 (Principle V: one press gives one tap however long it is
held); see [Amendment D21](#amendment-d21-design-impact).

## Summary

Firmware for an ESP32 (ESP-WROOM-32) two-key BLE HID keyboard. The keys type `1` and `2`.
Each key has a switchable double-tap mode: one press sends two taps with a uniformly random
75–100 ms key-down-to-key-down gap and a 25 ms tap hold (D18, D20). With the switch OFF, one
press sends a single 25 ms tap, like a pedal (D21). There are mode LEDs and a Bluetooth status LED, and the
device is USB-powered with every power-saving feature off.

Technical approach:
- All behaviour (debounce, single/double-tap state machine, sequencer, LEDs, boot pairing
  reset) is plain C++ in `lib/keypad_core`, unit-tested on macOS.
- A thin ESP32 layer runs a 1 ms input task. A separate, higher-priority HID task is the only
  caller of the HID library, and a log task drains a non-blocking ring buffer.
- BLE HID comes from HijelHID_BLEKeyboard 0.6.0 on NimBLE-Arduino 2.5.2. It is **vendored
  with five small patches**, because research found that the unmodified library:
  - slows the link when idle;
  - falls back to a 15 ms interval;
  - blocks 50–100 ms in the key path;
  - transmits at **+6 dBm instead of +9 dBm** because of a unit bug.

  Details in [research.md R1](research.md#r1-hid-library-hijelhid_blekeyboard-vendored-fork-with-five-patches).
- Bluetooth modem sleep is on in the stock framework build and is turned off through
  `custom_sdkconfig` (R4).

## Spike outcome

**Decision (2026-12-03)**: keep HijelHID_BLEKeyboard 0.6.0 on NimBLE-Arduino 2.5.2, vendored
with patches P1–P5 (R1). No R1 switch criterion was met, so fallback 1 (NimBLE direct) is
not needed. Evidence, recorded in [research.md "Spike results"](research.md#spike-results):

| Step | Result |
|---|---|
| S1 | Unpatched library pairs (Just Works) and types `1` on Windows 11 and Linux (T008); also on macOS. |
| S3 | Modem sleep compiled out via `custom_sdkconfig`; `esp_bt_sleep_disable()` returns `ESP_ERR_NOT_SUPPORTED` (T007). Needs platform 55.03.313 (R3). |
| S4 | TX readback is `ESP_PWR_LVL_P6` while the library logs 9 dBm: upstream unit bug confirmed, so P5 is needed (T007). |
| S6a | Unpatched, every host moves to latency 4 / 6 s after 5 s idle (macOS never returns to latency 0). With P1, Windows 11 and Linux hold 7.5 ms / latency 0 / 3 s through ≥ 60 s idle (T008, T010). |

## Technical Context

**Language/Version**: C++17 (`-std=gnu++17`). GCC (xtensa-esp-elf, from pioarduino) for the
device, Apple clang for native tests.

**Primary Dependencies**: pioarduino platform 55.03.313 (Arduino-ESP32 3.3.13, ESP-IDF 5.5.6; changed from 55.03.39 in spike S3, see research R3);
HijelHID_BLEKeyboard 0.6.0 @ `920dab5` (vendored and patched); NimBLE-Arduino 2.5.2.

**Storage**: NVS, used only by NimBLE for bond keys (FR-03). No application data.

**Testing**: Unity through PlatformIO `[env:native]` (`pio test -e native`); manual acceptance
tests AT-01–AT-21 on Windows 11 and Linux with `tools/keytest.html` and the serial log.

**Target Platform**: ESP32 dev board, `board = esp32dev`, 240 MHz, USB-C 5 V. Hosts: Windows
10/11, Linux (BlueZ). Development: macOS, zsh.

**Project Type**: Embedded firmware (PlatformIO project) plus one static HTML test tool.

**Performance Goals**: debounced edge → HID report handed to the stack ≤ 5 ms (NFR-01); tap
hold and gap ±5 ms on the device, gap within [60, 115] ms on the host (NFR-02, D20; not on Windows after idle, KL1); input
sampling every 1 ms (NFR-03, ≤ 2 ms required); LED reaction ≤ 50 ms (mode) and ≤ 100 ms
(status).

**Constraints**: no blocking in the input path; full power always (240 MHz, no sleep, no
modem sleep, +9 dBm, 7.5 ms / latency 0, continuous advertising at 20–30 ms); Wi-Fi off; all
constants in `include/config.h`; every version pinned; `-Wall -Wextra` with zero warnings
in project code.

**Scale/Scope**: 2 keys, 2 switches, 4 LEDs, 1 host at a time. About 600–900 lines of project
C++ plus a patch of about 150 lines to the vendored library, and one HTML file.

No NEEDS CLARIFICATION items remain. Every open technical point is decided in
[research.md](research.md), and the two empirical ones (R4 hybrid build, R9 Windows priming)
have a defined spike step and a default branch.

## Amendment D18: design impact

`requirements.md` v1.7 (D18, 2026-12-04) narrows the double-tap gap (FR-32) from [100, 250] to
**[50, 100] ms** and shortens the tap hold (FR-31) from 40 to **25 ms**, so the key is up for at
least 25 ms between the taps. The decision record is research R8; the Windows behaviour that
becomes known limitation KL1 is research R9.

- **No design change.** The `KeyChannel` state machine (data-model §2), `GapSource` (§3) and
  the core interfaces already use `TAP_HOLD_MS`, `DOUBLE_GAP_MIN_MS` and `DOUBLE_GAP_MAX_MS`
  by name. The `static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS)` still holds (25 < 50). A
  sequence now lasts 75–125 ms from the confirmed press (gap + hold).
- **Constants**: `include/config.h` → `TAP_HOLD_MS = 25`, `DOUBLE_GAP_MIN_MS = 50`,
  `DOUBLE_GAP_MAX_MS = 100`, commented `FR-31, D18` / `FR-32, D18`
  ([config contract](contracts/config.md)).
- **Unit tests** (Constitution II: they must fail first, then pass):
  - `test_gap_source.cpp`: `test_gap_limits_match_fr32` expects 50 / 100; add a check that
    `cfg::TAP_HOLD_MS == 25` (FR-31). The χ² cutoff is already derived from `RANGE` (51 bins,
    50 degrees of freedom, cutoff ≈ 86.7).
  - `harness.h`: the shared test gap `GAP = 200` fails its own range `static_assert`; use
    `GAP = 75`. The `HOLD` constant follows `cfg::TAP_HOLD_MS`.
  - `test_double_tap.cpp` and `test_link_loss.cpp`: re-derive every literal time against a
    sequence of t … t + 100 (gap 75, hold 25), keeping each test's intent. The literals that
    now fall outside the sequence: the second press at t + 150 and the second sequence's gap
    250 (use `cfg::DOUBLE_GAP_MAX_MS`); the switch OFF at t + 100; the link loss "in Gap" at
    250 ms (gap window is now [150, 200)); the `startSequence` comment (tap 1 125–150, tap 2
    200–225).
- **Host tool**: `tools/keytest.html` → `GAP_MIN = 35`, `GAP_MAX = 115`, `HOLD_TARGET = 25`
  and the lead text ([keytest contract](contracts/keytest-tool.md)).
- **README**: the 50–100 ms gap, the 25 ms hold and the constants table.
- **Acceptance**: AT-06 (Linux, binding on the device log; Windows character count only),
  AT-08 (reworded: the second press must land during the running sequence) and AT-15 are
  re-run; earlier results do not count ([quickstart](quickstart.md) §4).

## Amendment D19: design impact

`requirements.md` v1.8 (D19, 2026-12-04) adds FR-37: between two double taps of the same
button the key stays up for at least `DOUBLE_REPEAT_GAP_MS` = 50 ms, from tap 2's key-up to
the next tap 1's key-down. A press confirmed earlier is deferred, not dropped. Cause and
alternatives: research R13.

- **State machine** (data-model §2): `KeyChannel` gets a new state `Deferred` and two fields,
  `lastUp` (tick of the last tap 2 key-up) and `hasLastUp`. The `Tap2Down` exit records
  `lastUp`. A double-mode press confirmed in `Idle` with `now − lastUp < DOUBLE_REPEAT_GAP_MS`
  goes to `Deferred` and emits nothing; `poll()` starts the sequence (tap 1 key-down, `t0`,
  gap draw) on the first tick with `now − lastUp ≥ DOUBLE_REPEAT_GAP_MS`. `Deferred` counts
  as "in sequence" for button edges (FR-33, FR-34) and switch changes (FR-35); `cancel()`
  leaves it like any sequence state (FR-36), with nothing to release. The `WaitRelease` path
  needs no special case: the press after the release is checked against `lastUp` the same
  way. `hasLastUp` is cleared once the gap has passed, so a `millis()` wrap after 49.7 days
  can never defer a press. Single mode and the other channel never look at `lastUp` (FR-11).
  *Superseded by D21*: single taps now record and respect `lastUp` too; only the other
  channel never looks at it.
- **Ordering in one tick**: `poll()` runs before `step()` (unchanged), so a press confirmed on
  the tick of tap 2's key-up is deferred, never started on the same tick.
- **Configuration**: `include/config.h` gets `DOUBLE_REPEAT_GAP_MS = 50` (`FR-37, D19`);
  `kp::Timing` gets `repeatGap` after `gapMax`, filled in `src/main.cpp` and the test harness
  ([config contract](contracts/config.md), [core interfaces](contracts/core-interfaces.md)).
- **HID path and log**: unchanged. The deferred tap 1 is posted when it is emitted, so its
  `t0` in the `KEY` line is the emission tick, and the `W KEY … late` check (NFR-01) applies
  from the end of the deferral, as the NFR-01 exception requires. The up→down time between
  sequences is read from consecutive `KEY` lines (AT-22).
- **Unit tests** (Constitution II, written first): deferral when the next press is confirmed
  on the same tick as tap 2's key-up and 20 ms after it; no deferral at ≥ 50 ms; extra presses
  during the deferral ignored; release during the deferral still gives two taps; switch OFF
  during the deferral keeps double-tap; link loss during the deferral emits only the
  `releaseAll`; the other key and single mode (single mode: superseded by D21) are never delayed; after a `WaitRelease` the
  next press is still held to 50 ms; `cfg::DOUBLE_REPEAT_GAP_MS == 50`.
- **Docs**: README (double-tap description and configuration table); acceptance AT-22 added
  to acceptance-results.md.

## Amendment D20: design impact

`requirements.md` v1.9 (D20, 2026-12-04) narrows the gap (FR-32) from [50, 100] to
**[75, 100] ms**, so with the unchanged 25 ms hold the key is up for at least 50 ms between
the two taps, the same minimum as between sequences (FR-37). Evidence: a Linux run where one
complete, on-time sequence with a 30 ms key-up lost a tap on the host
([log](logs/d20-linux-btn2-lost-tap.log)); research R8 "D20".

- **No design change**: constants only. `include/config.h` → `DOUBLE_GAP_MIN_MS = 75`
  (`FR-32, D20`). `static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS)` holds (25 < 75). A
  sequence lasts 100–125 ms from the confirmed press.
- **Unit tests**: `test_gap_limits_match_fr32` expects 75 / 100. The χ² cutoff is derived from
  `RANGE` (26 bins, 25 degrees of freedom, cutoff ≈ 52.7). The shared test gap `GAP = 75`
  stays valid (the minimum), so every sequence-timing test keeps its times.
- **Host tool**: `tools/keytest.html` → `GAP_MIN = 60`, `GAP_MAX = 115`, lead text.
- **README**: 75–100 ms gap, host range 60–115 ms, configuration table.
- **Acceptance**: AT-06, AT-08, AT-15 and AT-22 run on the D20 build.

## Amendment D21: design impact

`requirements.md` v1.10 (D21, 2026-12-05) turns single mode into a pedal: a confirmed press
sends one tap (key-down, `TAP_HOLD_MS` = 25 ms, key-up) at once; holding or releasing the
button changes nothing. New FR-22 makes a single tap a sequence of one tap, so FR-34 (same
button ignored while it runs or is deferred), FR-36 (link loss cancels it) and FR-37 (≥ 50 ms
key-up between two sequences of the same button, in any combination of modes, early press
deferred) apply to it. FR-21 is rewritten: the mode is read at the press; a switch change
during a single tap lets it finish. Constitution v1.1.0, Principle V: a button held for 10 s
gives one press/release. Design choice and alternatives: research R14.

- **State machine** (data-model §2): `SingleHeld` is removed; a single-mode press runs through
  the same states as a double tap. New field `seqMode`, the mode of the current press, fixed
  at the press edge (FR-21, FR-35). In `Idle` a press in **either** mode goes to `Deferred` if
  `hasLastUp` and `now − lastUp < DOUBLE_REPEAT_GAP_MS`, otherwise starts at once:
  `keyDown(key, seqMode)`, `t0 = now`, and a gap draw **only** for a double tap (a single tap
  consumes no random number). `Tap1Down` → `keyUp(key, seqMode)`; for a single tap this ends
  the sequence (`lastUp = now`, `hasLastUp = true`, then `buttonDown ? WaitRelease : Idle`),
  for a double tap it goes to `Gap` as before. `lastUp` becomes "the last key-up of any
  sequence", so the 50 ms applies single→single, single→double and double→single.
  `inSequence()` (edges only update `buttonDown`; switches are ignored) and `cancel()` are
  unchanged and now cover single taps (FR-22, FR-34, FR-36).
- **Switch handling**: `KeyChannel::onSwitchOn()` and its call in `Keypad::tick` are removed:
  with `seqMode` fixed at the press there is nothing to do on a switch change (FR-21). Switch
  edges are still logged (FR-60) and still drive the mode LEDs (FR-41). The order in one tick
  (switches, then `poll()`, then `step()`) is unchanged, so a press confirmed on the same tick
  as a switch edge still uses the new switch state.
- **Configuration**: no new constant. `TAP_HOLD_MS` now also sets the single-tap hold
  (comment `FR-31, FR-20, D21`); `DOUBLE_REPEAT_GAP_MS` keeps its name and applies to both
  modes (comment `FR-37, D19, D21`). `static_assert`s unchanged
  ([config contract](contracts/config.md)).
- **HID path and log**: unchanged code. A single tap posts `keyDown`/`keyUp` with
  `Mode::Single`; the log shows `KEY 1 down mode=single tap=1` and `KEY 1 up mode=single
  tap=1` 25 ms later, and nothing at the release ([serial log](contracts/serial-log.md)). The
  queue sees at most 2 commands per single tap (data-model §8 sizing still holds). The NFR-01
  `late` check applies from the emission tick, which covers a deferred single tap.
- **Unit tests** (Constitution II, written first, red before the state-machine change):
  - single mode: one press → down at the confirmed tick, up `TAP_HOLD_MS` later, nothing at
    release; a 10 s hold gives exactly one down and one up (Constitution V); an early release
    (5 ms debounce) changes nothing; the two keys tap independently (FR-11); a button held at
    boot is still ignored until released (FR-08); bouncy presses still give 100 + 100 calls;
  - FR-22/FR-37: single after single, single after double and double after single within
    50 ms are deferred to `lastUp + 50`; switch ON during a deferred single tap keeps it
    single; a press during a running single tap (5 ms debounce)
    is ignored; a release during a deferred single tap still gives one tap;
  - FR-21: switch ON during a single tap, and while the button stays held after it, gives no
    double tap; the next press is a double tap; mode sampled at the confirmed press edge;
  - FR-36: link loss during a single tap and during a deferred single tap → one
    `releaseAll`, nothing more for that press;
  - existing tests that encode the old mirror behaviour are rewritten:
    `test_press_and_release_emit_down_and_up`, `test_two_keys_overlap`,
    `test_button_held_at_boot_is_ignored_until_released` (single mode);
    `test_other_key_independent`, `test_switch_change_during_sequence_applies_next_press`,
    `test_switch_on_while_single_held`, `test_mode_sampled_at_confirmed_press_edge`,
    `test_single_mode_not_deferred` (double tap); `test_loss_with_single_key_held` (link loss);
    `test_no_key_events_until_pressed_again` (boot gesture: the new press now gives down and up).
- **Host tool**: `tools/keytest.html` needs no logic change (it already reports holds and
  marks autorepeat); its lead text describes single mode as one 25 ms tap per press.
- **Docs**: README (single-mode description, configuration table comments);
  acceptance-results.md (D21 note; AT-04, AT-05, AT-09, AT-10, AT-13, AT-14 reopened; new
  AT-23 row); quickstart AT groups.
- **Acceptance**: AT-04, AT-05, AT-09, AT-10, AT-13, AT-14 and new AT-23 run on the D21 build.
  The open lost-tap issue OI-001 is left as is (user decision); if its hypothesis H1 (25 ms
  hold too short) is confirmed, `TAP_HOLD_MS` changes for both modes.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle / gate | How the plan complies | Pre-research | Post-design |
|---|---|---|---|
| **I. Requirements Traceability** | Spec, plan, research, data model and contracts use `requirements.md` IDs unchanged. `data-model.md` §2 maps every transition to an FR. Tasks and code comments will carry the IDs. The quickstart maps every AT to a story. Nothing from §6 (out of scope) is planned. | ✅ | ✅ |
| **II. Hardware-independent, test-covered core** *(non-negotiable)* | `lib/keypad_core` uses only the standard library. `Clock`, `Random`, `HidSink` and `EventLog` are injected ([core-interfaces](contracts/core-interfaces.md)). `src/` holds only pin I/O, tasks, the HID adapter and logging. The Unity coverage list matches NFR-08. A grep gate checks for forbidden includes. | ✅ | ✅ |
| **III. Non-blocking, deterministic timing** | 1 ms `vTaskDelayUntil` input task; the core is pure state machines with no `delay()`. The HID library is called from one task only, and library blocking is removed (P1, P2, P4) and in any case isolated from input sampling (R7). `esp_random()` with rejection sampling (R8). Logging goes through a ring buffer. | ✅ | ✅ |
| **IV. Full power, maximum link quality** *(non-negotiable)* | `setCpuFrequencyMhz(240)` plus readback (R5); no PM or sleep APIs (grep gate); modem sleep compiled out and disabled at runtime (R4); +9 dBm with the P5 fix and readback (R6); 7.5/0/3000 requested with no slower fallback (P2); idle saving removed (P1); advertising continuous at 20–30 ms (P5); no fake reports. P4's optional `wakeLink()` resends the *current* report on a real press, so it is not a keep-alive (R9). | ✅ | ✅ |
| **V. Fail-safe key output** | Commands are dropped unless `isPaired()` (FR-06). `releaseAll` once on link loss, and channels go to `WaitRelease` (FR-07/36). Same-key presses during a sequence are ignored, and mode changes apply from the next press (FR-21/34/35). A button held at boot is ignored until released (FR-08). The core never generates repeats. The task watchdog is on, and `input` and `hid` feed it (R7). | ✅ | ✅ |
| **VI. Single source of configuration, reproducible builds** | `include/config.h` holds every constant, with `static_assert` guards ([config contract](contracts/config.md)). The platform URL, NimBLE `@2.5.2`, the vendored library's upstream commit and Unity are pinned. `-Wall -Wextra -Werror` on `src/` and `keypad_core`. No runtime configuration. | ✅ | ✅ |
| **VII. Observable by default** | All FR-60 lines are specified in the [serial-log contract](contracts/serial-log.md), produced without blocking; the `CONN` lines come from the P3 callback. `tools/keytest.html` follows the [keytest contract](contracts/keytest-tool.md). | ✅ | ✅ |
| **Constraints: pins, toolchain, hosts** | Pin map and forbidden pins come from `config.h` and are checked by `static_assert`. pioarduino 55.03.313 verified by the spike build (55.03.39 replaced, research R3; requirements §7.1 / D16 and constitution v1.0.1 amended 2026-12-04). `upload_speed = 460800`, no hard-coded port. Hosts are Windows 11 and Linux; Linux is the primary host for now and the Windows first-report delay after idle is known limitation KL1 (D18). | ✅ | ✅ |
| **Workflow gate 1: spike first** | Research "Spike plan" S1–S4 and S6a (with and without P1) run before any core or device code (tasks T006–T010). The modem-sleep sdkconfig check is a stop gate. Results go into research.md; the library decision goes into a "Spike outcome" section of this file. S5 and S6b follow later and can only narrow the R9 branch. | ✅ | ✅ |
| **Workflow gates 4–6: merge and acceptance** | Quickstart §2 (`pio run`, `pio test`), §5 static checks, §4 AT groups on both OSes; Windows re-pair note in the [BLE contract](contracts/ble-hid-device.md). | ✅ | ✅ |

**Result: PASS.** The one deviation from the literal wording of a requirement is recorded in
Complexity Tracking.

**Re-check for D18 (2026-12-04): PASS.** Only constant values, test fixtures, the host tool's
thresholds and documents change. requirements.md was amended first (I); the core tests are
updated before the constants (II); timing stays tick-driven with no blocking (III); KL1 adds
no keep-alive or fake report (IV, NFR-04); all values stay in `include/config.h` (VI). No new
Complexity Tracking entry.

**Re-check for D19 (2026-12-04): PASS.** requirements.md was amended first, with the NFR-01
exception recorded (I). The change is a pure `keypad_core` state, tested before it is
implemented (II). The deferral is a tick-driven deadline in `poll()`, with no `delay()` or
waiting (III). No report is invented or repeated (IV, V: the deferred press still gives
exactly two taps, link loss still releases everything once). The 50 ms value is in
`include/config.h` (VI). Nothing new in the log (VII). No new Complexity Tracking entry.

**Re-check for D20 (2026-12-04): PASS.** requirements.md amended first (I); the gap test is
updated before the constant (II); only a `config.h` value, the host tool thresholds and
documents change (III–VII unaffected). No new Complexity Tracking entry.

**Re-check for D21 (2026-12-05): PASS.** requirements.md (v1.10) and the constitution
(v1.1.0) were amended first, and the spec carries FR-22 and AT-23 (I). The change is confined
to `keypad_core` (`KeyChannel`, one call removed from `Keypad`), with the tests rewritten and
seen failing before the state machine changes (II). The single tap reuses the tick-driven
`Tap1Down` deadline and the `Deferred` wait; no blocking (III). No report is invented to keep
the link busy (IV). Principle V as amended: one press gives exactly one key-down and one
key-up however long the button is held, the core generates no repeats, the mode never changes
mid-sequence, link loss still releases everything once. No new constant; the existing ones
stay in `include/config.h` (VI). Log format unchanged (VII). No new Complexity Tracking entry.

### Implementation re-check (T056, 2026-12-03)

Re-checked against the code on `new_power` after T016–T019, T029, T036–T040, T048, T050 and
T053–T055, and against the spike results in research.md.

| Principle | Status in code | Evidence |
|---|---|---|
| I | ✅ Every FR/NFR ID in spec.md is referenced in code, tests, tools or `platformio.ini`. | `tools/check.sh` (FR-04 and NFR-06 comments added in T053). |
| II | ✅ `lib/keypad_core` includes only the standard library; 44 Unity tests pass. | `tools/check.sh`, `pio test -e native`. |
| III | ✅ with one open measurement. The input task never blocks. P1, P2 and P4 removed every `delay()` in the key path; the first-key latency fell from 59 ms to 0 ms. 3 of 94 key-downs on Linux still took 4–8 ms *inside* the library call (NimBLE notify), one above the 5 ms NFR-01 budget. The `hid` task now logs `W KEY … late` with the library call time; T034 measures it on both OSes. | `logs`: T048 smoke test; `src/ble_hid_sink.cpp`. |
| IV | ✅ R4 primary branch taken: `custom_sdkconfig` removes modem sleep, `#error` guard in `src/radio.cpp`, runtime `ESP_ERR_NOT_SUPPORTED`. TX readback P9 on ADV, SCAN, DEFAULT and the connection (S4 "after"). Link 7.5 ms / 0 / 3000 ms at connect and after authentication. **R9 branch: no loss** (T030, S5 on Windows 11): the firmware never calls `wakeLink()` (`cfg::WAKE_ON_RAW_PRESS = false`); T032 not needed. | Boot and `CONN` log lines; `tools/check.sh`. |
| V | ✅ `isPaired()` gate, `release_all reason=link_lost` on every disconnect, pairing reset clears bonds and drops a host that reconnected during the hold (observed on Linux). | T048 smoke test log. |
| VI | ✅ Pins, timings, names and radio values come from `include/config.h`. FreeRTOS plumbing values given literally by the tasks (queue length 32, task priorities, core and stack sizes, the 10 ms queue timeout and the 5 ms log drain period) are named `constexpr` constants at the top of the `src/` file that owns them, not `config.h` entries, because contracts/config.md fixes that file's contents. | `src/*.cpp`. |
| VII | ✅ Every row of the serial-log contract is produced (T050). Additions: `tap=` and `t0=` on both key lines, and the `W KEY … late` diagnostic (contract updated). The boot banner carries the Bluetooth MAC read from eFuse. | `contracts/serial-log.md`, boot log. |

**Implementation notes that differ from the task text**:
- T048: `I GEST bonds_cleared` is logged once, by the `hid` task after `kb.clearBonds()` has run.
  `LogEventLog::gesture()` logs only `aborted`, so the line is not printed twice.
- T019 step 8: the separate `I BOOT mac=` line is folded into the boot banner (T050).
- Garbled serial lines (characters missing mid-line) were caused by UltiMaker Cura on the
  development Mac opening the same serial port to probe for 3D printers (`lsof`). Not a
  firmware issue; close Cura while capturing logs.

## Project Structure

### Documentation (this feature)

```text
specs/001-ble-two-key-keypad/
├── spec.md
├── plan.md               # this file
├── research.md           # R1–R12, spike plan and results
├── data-model.md         # debouncer, key channel state machine, link state, LEDs, gesture
├── quickstart.md         # build, test, flash, acceptance run, static checks
├── contracts/
│   ├── core-interfaces.md
│   ├── ble-hid-device.md
│   ├── serial-log.md
│   ├── config.md
│   └── keytest-tool.md
├── checklists/
│   └── requirements.md
├── tasks.md              # /speckit-tasks
├── acceptance-results.md # AT results per OS (created by the first MANUAL acceptance task)
└── logs/                 # captured serial logs (AT-19)
```

### Source Code (repository root)

```text
platformio.ini                     # [env:esp32dev], [env:native], temporary [env:spike]; all versions pinned (NFR-10)
include/
└── config.h                       # pins, timings, names, radio, log level (NFR-07)
lib/
├── keypad_core/                   # plain C++17, no Arduino/BLE (NFR-08, Principle II)
│   ├── library.json               # platforms "*", -Wall -Wextra -Werror
│   ├── interfaces.h               # Clock, Random, HidSink, EventLog, Key, Mode, LinkState
│   ├── debouncer.h/.cpp           # FR-50..FR-52
│   ├── gap_source.h/.cpp          # FR-32 uniform draw, rejection sampling
│   ├── key_channel.h/.cpp         # FR-20..FR-37 state machine (single tap = 1-tap sequence, D21)
│   ├── led_logic.h/.cpp           # FR-41..FR-43
│   ├── boot_gesture.h/.cpp        # FR-08
│   └── keypad.h/.cpp              # composes the above; tick(Inputs, LinkState) → Outputs
└── HijelHID_BLEKeyboard/          # vendored 0.6.0 @ 920dab5 + patches (NFR-04, research R1)
    ├── UPSTREAM.md                # upstream URL, tag, commit, patch list
    ├── patches/                   # P1..P5 as .patch files (reviewable diff vs upstream)
    ├── library.properties
    └── src/…
src/
├── spike/spike_main.cpp           # library spike (requirements §7.4); deleted before merge
├── main.cpp                       # setup(): CPU 240, LEDs LOW, pins, BLE begin, tasks; loop() deletes itself
├── input_task.h/.cpp              # 1 ms sampling, Keypad::tick, LED writes (NFR-03)
├── ble_hid_sink.h/.cpp            # HidSink → queue; hid task: sole HID caller, isPaired gate, LinkState
├── radio.h/.cpp                   # TX, link policy and advertising from config.h; readbacks; modem-sleep #error guard (FR-05, FR-09, NFR-12)
└── log.h/.cpp                     # ring buffer + log task, FR-60 formats
test/
└── test_keypad_core/
    ├── test_main.cpp              # Unity runner; weak stubs for run_*_tests()
    ├── fakes.h                    # FakeClock, ScriptedRandom, SeededRandom, RecordingSink, RecordingLog
    ├── test_debouncer.cpp         # FR-51, FR-52
    ├── test_single_mode.cpp       # FR-20..FR-22, FR-11, FR-08 (held at boot), D21
    ├── test_double_tap.cpp        # FR-21, FR-30..FR-35
    ├── test_gap_source.cpp        # FR-32 range and distribution
    ├── test_leds.cpp              # FR-40..FR-43
    ├── test_link_loss.cpp         # FR-07, FR-36
    └── test_boot_gesture.cpp      # FR-08
tools/
├── keytest.html                   # FR-61
└── check.sh                       # static compliance checks (quickstart §5)
```

**Structure Decision**: one PlatformIO project, laid out as suggested in requirements §7.5.
The vendored-library variant is chosen (R1). `radio.*` is split out of `main.cpp` so that all
NFR-12/FR-05 checks sit in one reviewable file. `[env:native]` compiles only
`lib/keypad_core` and `test/`.

## Complexity Tracking

| Deviation | Why needed | Simpler alternative rejected because |
|---|---|---|
| NFR-04 asks for a fork whose patch is "minimal" and removes the idle power saving. The vendored fork carries **five** patches (P1–P5), not one. | P2 (no 15 ms fallback), P4 (no blocking 50 ms prime) and P5 (TX power +6 → +9 dBm, 20–30 ms advertising) each fix an unmodified-library behaviour that breaks a MUST: FR-09, NFR-01/02 and FR-05 respectively. P3 is needed to log granted parameters (FR-60). Each patch is small and local, and they are kept as separate files. | *Single P1 patch only*: AT-06 would fail (every tap 1 after more than 0.8 s idle is 50 ms late), FR-05 would silently run at +6 dBm, and FR-09 would be broken when a host refuses 7.5 ms. *Fallback 1 (NimBLE direct)*: requirements order the fork first; it remains plan B with explicit switch criteria (R1). |
| A sixth patch, P6 (T050 follow-up): reports are notified to the connected host's handle only. | NFR-01: the handle-less notify wrote an NVS flag for every bonded but disconnected host on the first report after each connection, 4–9 ms in the key path. Found with the `W KEY … late` diagnostic. 5 code lines. | *Keeping one bond only*: FR-03/FR-04 allow several hosts, and clearing bonds to hide the stall is not a fix. |
| P2 is larger than "small": +37 code lines, −103 lines (T036). | The upstream `_checkActiveApplied()` (key-event link check, 100 ms first-key wake, two fallbacks) had to go entirely for FR-09 and NFR-03; deleting it is most of the diff. The new code is the `setLinkPolicy()` store, `_requestPolicy()` and the `onConnParamsUpdate` re-request. | *Keeping the function and only disabling the fallbacks*: it would still run on key events and block 100 ms on the first key after connect. |
| Three FreeRTOS tasks instead of a single `loop()` | The library can block in its report path (notify retries, priming). Isolating it in the `hid` task keeps the 1 ms sampling and sequencer deadlines intact (NFR-03), and gives the "one task calls the library" rule (§7.5) a concrete owner. | *Single loop*: any library block stalls sampling and shifts tap timing. |

## Phase status

- Phase 0 (research): **complete**. See [research.md](research.md). The spike results section
  will be filled by the first implementation task.
- Phase 1 (design and contracts): **complete**. See [data-model.md](data-model.md),
  [contracts/](contracts/), [quickstart.md](quickstart.md). The post-design Constitution
  Check passes.
- Phase 2 (tasks): complete, see [tasks.md](tasks.md).
- Amendment D18 (2026-12-04): plan, research R8/R9, data model, contracts and quickstart
  updated; tasks in Phase 10.
- Amendment D19 (2026-12-04): plan, research R13, data model, contracts and quickstart
  updated; tasks in Phase 11.
- Amendment D20 (2026-12-04): plan, research R8, data model, contracts and quickstart
  updated; tasks in Phase 12.
- Amendment D21 (2026-12-05): plan, research R14, data model, contracts and quickstart
  updated; tasks in Phase 13 (T090–T102).
- Implementation: all code tasks done (T032 not needed after T030). Remaining: the MANUAL
  acceptance tasks T024, T034, T041, T042, T049, T051, T052, T057.
