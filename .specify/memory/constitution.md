<!--
Sync Impact Report
==================
Version change: 1.0.1 → 1.1.0
Bump rationale: MINOR. Principle V's repeat rule is materially changed for requirements v1.10
(D21): single mode no longer mirrors the button with host autorepeat; one press gives exactly
one tap however long the button is held. No principle is removed or renamed.

Modified principles:
  - V. Fail-Safe Key Output (title unchanged): bullet "The firmware never generates key repeats
    itself; autorepeat belongs to the host OS (FR-20)" → firmware MUST NOT generate repeats;
    in single mode one press = one key-down + one key-up however long it is held (e.g. 10 s
    hold = one press/release); the key is never down long enough for host autorepeat
    (FR-20, FR-22, D21).

Added sections: none
Removed sections: none

Dependent artifacts (read the constitution at runtime, not modified by this command):
  - .specify/templates/plan-template.md, spec-template.md, tasks-template.md: no edit required.
  - specs/001-ble-two-key-keypad/plan.md Constitution Check: re-check Principle V for D21 in
    the next /speckit-plan run.

Source: requirements.md v1.10 (2026-12-05, D21).

Deferred TODOs: none. Remove this report before committing (as in earlier amendments).
-->

# DotaKeypad Firmware Constitution

## Core Principles

### I. Requirements Traceability

`requirements.md` is the authoritative product requirements document. Every artifact in the
Spec Kit flow MUST stay traceable to it.

- Requirement IDs (`FR-*`, `NFR-*`, `AT-*`) and decision IDs (`D*`) MUST be carried verbatim
  into `spec.md`, `plan.md`, `tasks.md`, and code comments at the point of implementation.
- Every task MUST name the requirement ID(s) it satisfies. Every FR and NFR MUST map to at
  least one task and, where section 5 defines one, to an acceptance test.
- RFC 2119 keywords keep their meaning: a MUST in `requirements.md` is never downgraded in a
  derived artifact. A conflict between a derived artifact and `requirements.md` is resolved in
  favour of `requirements.md`, or by amending `requirements.md` first.
- Features listed as out of scope (requirements §6) MUST NOT be added, even partially.

Rationale: the requirements were written as Spec Kit input; keeping IDs end-to-end makes
`/speckit-analyze` and acceptance testing mechanical rather than interpretive.

### II. Hardware-Independent, Test-Covered Core (NON-NEGOTIABLE)

All behavioural logic lives in `lib/keypad_core/` as plain C++ with no `Arduino.h`, BLE,
FreeRTOS or ESP-IDF includes.

- Debouncing, the single/double-tap state machine, the double-tap sequencer, LED logic and the
  boot pairing-reset gesture MUST be implemented in the core.
- Time, randomness and HID output MUST reach the core only through injected interfaces
  (`Clock`, `Random`, `HidSink`). The core MUST NOT read globals, pins or wall time directly.
- Board glue (`src/`) is limited to pin I/O, wiring of modules, the BLE HID adapter and
  logging. It MUST NOT contain mode, timing or debounce decisions.
- Unity tests in the PlatformIO `native` environment MUST cover at least FR-08, FR-11,
  FR-20–FR-36, FR-41, FR-43 (pattern selection) and FR-51–FR-52 (NFR-08). A change to core
  behaviour MUST land with a test that fails without it.

Rationale: timing and state-machine bugs are cheap to find on the Mac with a fake clock and
expensive to find with a keyboard, a radio and a stopwatch.

### III. Non-Blocking, Deterministic Timing

The input-to-report path MUST be event-driven and non-blocking.

- No `delay()`, busy waits, or blocking calls (including the library's `tap()`) in the input,
  debounce or sequencer path. Use `millis()`-style state machines, FreeRTOS timers or tasks
  (NFR-03).
- Inputs MUST be sampled at least every 2 ms; a debounced edge MUST reach the BLE stack within
  5 ms (NFR-01); tap hold and tap-to-tap interval MUST be within ±5 ms of target on the device
  (NFR-02).
- Double-tap gaps MUST be drawn per sequence, uniformly, from the hardware RNG
  (`esp_random()`) within the configured inclusive bounds (FR-32).
- The HID library MUST be called from one task only. Logging MUST NOT block the input path.

Rationale: the product's whole value is precise, human-like timing; any blocking call
directly corrupts the measured intervals.

### IV. Full Power, Maximum Link Quality (NON-NEGOTIABLE)

The device is USB-powered with no battery. Power consumption is not a goal; responsiveness and
link reliability are. Every power-saving feature MUST be off at all times (NFR-12, D1).

- CPU fixed at 240 MHz, set and verified at boot. No `esp_pm_configure()`, no light or deep
  sleep, no library `beforeSleep()`/`afterWake()`. Bluetooth controller modem sleep disabled
  and verified in `sdkconfig`.
- BLE TX power set explicitly to the maximum (+9 dBm) for advertising, scan response and every
  connection, and never lowered (FR-05).
- The device MUST always request a 7.5 ms connection interval, slave latency 0, 3000 ms
  supervision timeout, and MUST NOT request slower parameters after idle (FR-09, NFR-04). Any
  library idle-slowdown behaviour MUST be removed at the source (pinned fork or NimBLE
  fallback), never masked by fake or empty key reports.
- Advertising runs continuously while disconnected, with no timeout or slow phase.
- Wi-Fi stays off; only BLE is used (NFR-11).

Rationale: an earlier project failed at default TX power, and idle link slowdown loses or
delays the first press after a pause, which breaks the double-tap timing guarantee.

### V. Fail-Safe Key Output

The host MUST never see a stuck, phantom, duplicated or queued key.

- Key events while no host is connected and authenticated (`isPaired()`) are dropped, never
  queued (FR-06).
- On disconnect, running sequences are cancelled and all keys released (FR-07, FR-36).
- A repeated press of the same key during its sequence is ignored, not queued (FR-34). A press
  never changes mode mid-flight: mode changes apply from the next press (FR-21, FR-35).
- Buttons held at boot produce no key events until released once (FR-08).
- The firmware MUST NOT generate key repeats. In single mode one press gives exactly one tap,
  one key-down and one key-up, however long the button is held: a button held for 10 s
  produces a single press/release. The key is never left down long enough for host autorepeat
  to start (FR-20, FR-22, D21).
- Mode LEDs reflect the switches regardless of BLE state (FR-41); the watchdog stays enabled
  (NFR-05).

Rationale: an unexpected keystroke in a game is worse than a missed one; every edge case
resolves toward "release and do nothing".

### VI. Single Source of Configuration, Reproducible Builds

- All pins, timings, names, TX power level and log level MUST be defined in
  `include/config.h` and nowhere else (NFR-07). No magic numbers for these in other files.
- The platform and every library MUST be pinned to an exact version, tag or commit in
  `platformio.ini` (NFR-10). Floating ranges and unpinned Git URLs are forbidden.
- Project code MUST compile without warnings under `-Wall -Wextra` (NFR-09).
- Runtime reconfiguration of keys or timings is out of scope and MUST NOT be added.

Rationale: a keypad built six months later from the same commit must behave identically.

### VII. Observable by Default

The firmware MUST explain itself over the serial log (UART0, 115200 baud) as specified in
FR-60: boot banner (firmware version, chip, CPU frequency, MAC, TX power), BLE lifecycle
events, granted connection parameters at connect and every update, every key event with a
millisecond timestamp and mode, and every debounced switch change. The log level is a
compile-time flag, INFO by default. Host-side timing is verified with the self-contained
`tools/keytest.html` (FR-61).

Rationale: several acceptance tests (AT-15, AT-19, AT-21) are judged from the log, and BLE
problems are otherwise invisible.

## Hardware, Platform and Scope Constraints

- **Board**: ESP32 dev board with ESP-WROOM-32, PlatformIO `board = esp32dev`, USB-C 5 V only.
- **Pin map**: as in requirements §2.3. Inputs use `INPUT_PULLUP` and are active LOW; outputs
  are active HIGH. GPIO 0, 5, 12, 15 (strapping), 6–11 (flash), 1 and 3 (UART0) MUST NOT be
  used; GPIO 34–39 MUST NOT be used for buttons or switches. GPIO2 is allowed only as the
  on-board LED. LED pin current stays ≤ 10 mA via series resistors.
- **Toolchain**: pioarduino platform pinned to release 55.03.313 (Arduino-ESP32 3.3.13,
  ESP-IDF 5.5.6), exact release URL
  `https://github.com/pioarduino/platform-espressif32/releases/download/55.03.313/platform-espressif32.zip`.
  55.03.39 is not used: its SCons 4.8.1 pin conflicts with PlatformIO Core 6.2.0 (SCons
  4.11.1) in the `custom_sdkconfig` hybrid compile that removes modem sleep. The 61.x line
  (Arduino 4.0 / ESP-IDF 6.1) is not used while HijelHID_BLEKeyboard does not support it.
  The official `platform = espressif32` MUST NOT be used.
  `upload_speed = 460800`; no serial port hard-coded in `platformio.ini`.
- **Libraries**: HijelHID_BLEKeyboard on NimBLE-Arduino 2.5.x (D9). Fallback order if the
  spike fails: (1) HID directly on NimBLE-Arduino, (2) patched T-vK/ESP32-BLE-Keyboard.
  The choice and its evidence MUST be recorded in `plan.md`.
- **Hosts**: Windows 10/11 and Linux (BlueZ) are the acceptance hosts. macOS is the development
  host only; build, upload and native tests MUST work there with zsh and Apple clang.
- **HID**: BLE HID over GATT, "Just Works" pairing, bonds in NVS, top-row usages 0x1E/0x1F,
  no modifiers, no keypad keys. One host at a time.
- **Out of scope** (requirements §6): battery and any power optimisation, Wi-Fi, OTA, app or
  web configuration, runtime key/timing changes, multi-host, Bluetooth Classic HID, non-US
  top-row layouts, macOS/iOS/Android acceptance.

## Development Workflow and Quality Gates

1. **Spike first.** Before main implementation, a minimal library spike (requirements §7.4)
   MUST confirm pairing and typing on Windows and Linux, read back CPU frequency, check modem
   sleep in `sdkconfig`, and log granted connection parameters with and without the
   idle-saving patch. Its outcome decides the HID library and is recorded in `plan.md`.
2. **Plan gate.** `/speckit-plan` MUST complete a Constitution Check against Principles I–VII
   before Phase 0 and again after Phase 1. Any deviation MUST be listed in Complexity Tracking
   with the requirement ID affected and why no compliant alternative works.
3. **Test-first for core logic.** Native Unity tests for a core behaviour are written before
   or with its implementation and MUST pass before board integration.
4. **Merge gates.** Every change MUST pass:
   - `pio run -e esp32dev` with zero warnings in project code;
   - `pio test -e native` with all tests green;
   - a check that all touched requirement IDs appear in code comments and `tasks.md`.
5. **Acceptance.** A feature is done only when its mapped acceptance tests (AT-01–AT-21) pass
   on both Windows 11 and Linux, unless the test names one OS, using `tools/keytest.html`
   and the serial log as evidence.
6. **Windows HID cache.** After any change to the HID descriptor or device name, the device
   MUST be removed and re-paired on Windows before testing.

## Governance

- This constitution governs all Spec Kit artifacts and code in this repository. Where it
  conflicts with other practices, it prevails. `requirements.md` defines *what* the product
  does; this constitution defines *how* it is built and verified. The two MUST NOT contradict:
  a change to one that conflicts with the other requires amending both in the same change.
- **Amendments** are made through `/speckit-constitution`, recorded with a Sync Impact Report,
  and committed with a message stating the new version. Relaxing a NON-NEGOTIABLE principle
  requires a corresponding decision entry in requirements §8.1.
- **Versioning** follows semantic versioning: MAJOR for removing or redefining a principle;
  MINOR for adding a principle or section or materially expanding guidance; PATCH for
  clarifications and wording.
- **Compliance review** happens at the `/speckit-plan` Constitution Check, at
  `/speckit-analyze` before implementation, and at every code review, where reviewers verify
  the merge gates above and reject undocumented deviations.

**Version**: 1.1.0 | **Ratified**: 2026-12-02 | **Last Amended**: 2026-12-05
