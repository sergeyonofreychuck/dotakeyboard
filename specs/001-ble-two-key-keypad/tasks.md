---

description: "Task list for the BLE Two-Key Keypad firmware"
---

# Tasks: BLE Two-Key Keypad

**Input**: Design documents from `specs/001-ble-two-key-keypad/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md),
[data-model.md](data-model.md), [contracts/](contracts/), [quickstart.md](quickstart.md),
constitution v1.0.0 (v1.1.0 since D21, Phase 13)

**Tests**: REQUIRED. NFR-08 requires Unity tests for FR-08, FR-11, FR-20–FR-37, FR-41, FR-43 and
FR-51–FR-52, and Constitution Principle II requires a test that fails before each core
behaviour is implemented. Test tasks come before their implementation tasks in every phase.

**Organization**: Tasks are grouped by user story (spec.md US1–US5). Every task names the
requirement IDs it serves. Copy those IDs into code comments at the point of implementation
(Constitution Principle I).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependency on an unfinished task)
- **[Story]**: User story from spec.md (US1–US5)
- **MANUAL**: needs a person with the board and a Windows 11 / Linux host. An agent prepares
  the build and records the results the person reports.

## Path Conventions

Single PlatformIO project at the repository root: `platformio.ini`, `include/`,
`lib/keypad_core/`, `lib/HijelHID_BLEKeyboard/`, `src/`, `test/test_keypad_core/`, `tools/`
(plan.md "Project Structure").

## Shared rules for every task

- `lib/keypad_core/` MUST NOT include `Arduino.h`, FreeRTOS, ESP-IDF or NimBLE headers. Only
  the C++ standard library is allowed (contracts/core-interfaces.md).
- No `delay()`, busy wait, `tap()` or `print()` in `lib/keypad_core/` or `src/input_task.cpp`
  (NFR-03).
- Every constant comes from `include/config.h` (NFR-07). No literal pins, timings or names
  anywhere else.
- Never call `esp_pm_configure`, `esp_light_sleep_start`, `esp_deep_sleep_start`,
  `beforeSleep`, `afterWake` or `setAfterWake*` (NFR-12).
- Gates after each task that touches code: `pio test -e native` green and
  `pio run -e esp32dev` with zero warnings in `src/` and `lib/keypad_core/` (NFR-09).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Project skeleton, pinned toolchain and the vendored, still unpatched HID library.

- [X] T001 Create `platformio.ini` at the repository root with `[platformio] default_envs = esp32dev` and three environments. (1) `[env:esp32dev]`: `platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.39/platform-espressif32.zip`, `board = esp32dev`, `framework = arduino`, `board_build.f_cpu = 240000000L`, `monitor_speed = 115200`, `upload_speed = 460800`, no `upload_port` or `monitor_port`, `lib_deps = h2zero/NimBLE-Arduino@2.5.2`, `build_flags = -DLOG_LEVEL=2`, `build_src_flags = -Wall -Wextra -Werror`, `build_src_filter = +<*> -<spike/>`, and `custom_sdkconfig =` followed by the indented line `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set` (research R3, R4, NFR-10, NFR-12). (2) `[env:spike]`: `extends = env:esp32dev`, `build_src_flags =` (empty), `build_src_filter = -<*> +<spike/>`. (3) `[env:native]`: `platform = native@<version>`, `test_framework = unity`, `lib_deps = throwtheswitch/Unity@<version>`, `build_flags = -Wall -Wextra`, `lib_ignore = HijelHID_BLEKeyboard, NimBLE-Arduino`, `test_build_src = no` (research R10). Fill both `<version>`s with exact versions before finishing this task: run `pio pkg install -e native` and take the native platform version from `pio pkg list -e native`, and take the current Unity release from `pio pkg show throwtheswitch/Unity`. No environment may contain an unpinned platform or library at any point (NFR-10, Constitution VI). Add a comment line citing NFR-10 above each pinned version, and a comment citing NFR-09 next to `-Werror`.
- [X] T002 [P] Create `.gitignore` at the repository root with `.pio/`, `.vscode/.browse.c_cpp.db*`, `.vscode/c_cpp_properties.json`, `.vscode/launch.json`, `.vscode/ipch`.
- [X] T003 [P] Create `include/config.h` exactly as in contracts/config.md: every constant in its table, using the names and values given (`PIN_BTN_1` = 32 … `WAKE_ON_RAW_PRESS` = `false`), as `constexpr` values in `namespace cfg`. Guard `TX_POWER_LEVEL` and `LOG_LEVEL` so the file still compiles on `native`: `#ifdef ARDUINO` for `ESP_PWR_LVL_P9`, and `#ifndef LOG_LEVEL` / `#define LOG_LEVEL 2`. Add the `static_assert`s listed under "Compile-time checks": `TAP_HOLD_MS < DOUBLE_GAP_MIN_MS <= DOUBLE_GAP_MAX_MS`; `INPUT_PERIOD_MS <= 2`; device name ≤ 29 characters; no pin in {0, 1, 3, 5, 6–11, 12, 15}; no input pin in 34–39 (requirements §2.4). Each constant gets a comment with its requirement ID (NFR-07).
- [X] T004 [P] Create `lib/keypad_core/library.json` with `"name": "keypad_core"`, `"version": "0.1.0"`, `"platforms": "*"`, `"frameworks": "*"`, and `"build": {"flags": ["-std=gnu++17", "-Wall", "-Wextra", "-Werror"]}` (NFR-09, Constitution VI).
- [X] T005 Vendor HijelHID_BLEKeyboard into `lib/HijelHID_BLEKeyboard/`. Clone `https://github.com/HijelHub/HijelHID_BLEKeyboard` into the session scratchpad and check out commit `920dab58a458165cfcec21ce9dbb3f43ee0a2f1c` (tag `0.6.0`). Copy only `src/`, `library.properties` and `LICENSE`, unmodified. Create `lib/HijelHID_BLEKeyboard/UPSTREAM.md` recording the upstream URL, tag, full commit hash, date 2026-11-04, the reason for vendoring (research R1, NFR-04, NFR-10), and an empty "Patches" table with columns `Patch | File | Requirement | Summary`. Create the empty directory `lib/HijelHID_BLEKeyboard/patches/` with a `.gitkeep`. Commit this pristine state on its own, so later patch files can be produced with `git diff` against it.

**Checkpoint**: `pio run -e esp32dev` resolves the platform and libraries. The first build is
slow because the `custom_sdkconfig` hybrid compile rebuilds the framework libraries.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Library spike (requirements §7.4, Constitution workflow gate 1); core interfaces
and test harness; non-blocking log; the input → core → HID task pipeline that every story
uses; the host timing tool.

**⚠️ CRITICAL**: No user-story work starts until this phase is complete. The spike gates
T007, T008 and T010 must pass first.

### Library spike (gate)

- [X] T006 Write the spike sketch `src/spike/spike_main.cpp`, built only by `[env:spike]`. Its `setup()` does the following:
  - call `setCpuFrequencyMhz(240)` and print `getCpuFrequencyMhz()`;
  - create `HijelHID_BLEKeyboard kb(cfg::DEVICE_NAME, cfg::MANUFACTURER, 100)`; call `kb.setLogLevel(HIDLogLevel::Normal)`, `kb.setSecurityMode(HIDSecurity::JustWorks)` and `kb.setTxPower(8)`, then `kb.begin()`;
  - print `NimBLEDevice::getPowerLevel()` for `ESP_BLE_PWR_TYPE_ADV`, `ESP_BLE_PWR_TYPE_SCAN` and `ESP_BLE_PWR_TYPE_DEFAULT`;
  - call `esp_bt_sleep_disable()` and print its `esp_err_to_name()` result.

  Its `loop()` does the following:
  - every 500 ms, print interval, latency and timeout from `NimBLEDevice::getServer()->getPeerInfo(0)` when `getConnectedCount() > 0`;
  - on a falling edge of `cfg::PIN_BTN_1` (`INPUT_PULLUP`, simple 25 ms debounce; blocking is allowed in the spike), call `kb.press(KEY_1)`, wait 40 ms, call `kb.release(KEY_1)`;
  - when `cfg::PIN_SW_DOUBLE_1` is ON, add a second tap after a 300 ms gap.

  Mark the file header "SPIKE ONLY — removed in T055". The spike may use literals and blocking calls; it is exempt from the shared rules above because it is deleted before merge (requirements §7.4; FR-01, FR-03, FR-05, NFR-04, NFR-12).
- [X] T007 Build and flash the spike with `pio run -e spike -t upload`, then record the result of spike step S3 (NFR-12, Constitution IV):
  - whether the `custom_sdkconfig` hybrid build succeeded on macOS (paste the build summary);
  - the generated sdkconfig: find it (`find . -name 'sdkconfig*' -newer platformio.ini -not -path './node_modules/*'`; typically `sdkconfig.esp32dev` in the project root or a file under `.pio/`), confirm it contains the line `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set`, and record its path so `tools/check.sh` (T053) can check it;
  - the printed `esp_bt_sleep_disable` result (expected `ESP_ERR_NOT_SUPPORTED`).

  Write all three into `specs/001-ble-two-key-keypad/research.md` under "Spike results". **Gate**: if the hybrid build fails or the sdkconfig line is missing, first try to fix the build: retry with network access, delete `.pio/` and rebuild, and if it still fails on macOS, build on a Linux machine. Record each attempt in research.md. If none of that works, stop and ask the person to decide. A runtime-only `esp_bt_sleep_disable()` does not meet Constitution IV ("verified in `sdkconfig`"), so using it needs a constitution amendment first (research R4 step 3).
- [X] T008 MANUAL: run spike steps S1, S2 and S4 (research.md "Spike plan"). S1: pair with Windows 11 (Settings → Bluetooth & devices) and with Linux (`bluetoothctl`), and type `1` into a text editor (FR-01, FR-03). S2: CPU readback is 240 (NFR-12). S4: TX readback before patching; expect `ESP_PWR_LVL_P6` (6), which confirms the upstream bug (FR-05). Also record the connection parameters each host grants after 60 s idle, unpatched: the "without patch" half of spike step S6a (NFR-04). Write all results to `research.md` "Spike results". **Gate**: if S1 fails on either OS, stop and follow the research R1 switch criteria (fallback 1: NimBLE direct) before continuing.
- [X] T009 Patch P1 in `lib/HijelHID_BLEKeyboard/src/HijelHID_BLEKeyboard.cpp` (research R1, NFR-04):
  - in `begin()`, do not call `ble_npl_callout_init` for `_idleCallout` (leave `_idleCalloutReady = false`), so `_startIdleTimer()` and `_stopIdleTimer()` become no-ops;
  - delete `_idleCalloutCb` and its declaration, or leave it compiled but unreachable with a comment;
  - make sure no path sets `_connState = _ConnState::Idle`, so `_transitionToActive()` and its `delay(HID_IDLE_WAKE_PAUSE_MS)` are unreachable.

  Mark the changes with `// DOTAKEYPAD P1 (NFR-04, NFR-12)`. Save the diff as `lib/HijelHID_BLEKeyboard/patches/P1-no-idle-power-saving.patch` and add a row to `UPSTREAM.md`. This patch sits in the spike gate because Constitution workflow gate 1 requires the spike to compare granted parameters with and without it.
- [X] T010 MANUAL: spike step S6a, "with patch" half (Constitution workflow gate 1, NFR-04, FR-09). Rebuild and flash the spike (`pio run -e spike -t upload`) with P1 applied. On Windows 11 and on Linux, connect, leave idle 60 s, and record the parameters the spike prints every 500 ms. Compare with the unpatched baseline from T008: with P1 the interval and latency must not change during idle. Write the comparison into `research.md` "Spike results". Then record the HID library decision and its evidence (S1, S3, S4, S6a) in `plan.md` under a new "Spike outcome" heading after "Summary" (constitution "Libraries" constraint). **Gate**: if the link still slows down during idle with P1, apply the research R1 switch criteria before continuing.

### Core contracts and test harness

- [X] T011 [P] Create `lib/keypad_core/interfaces.h` exactly as in contracts/core-interfaces.md "Injected interfaces": namespace `kp`; `using Ms = uint32_t`; `enum class Key : uint8_t { K1 = 0x1E, K2 = 0x1F }` (FR-10); `enum class Mode { Single, Double }`; `enum class LinkState { Pairing, Waiting, Ready }`; abstract `Clock`, `Random`, `HidSink` (`keyDown(Key, Mode)`, `keyUp(Key, Mode)`, `releaseAll()`, `clearBonds()`, virtual `wake()` with an empty default body) and `EventLog` (`switchChanged(uint8_t index, bool on)`, and virtual `gesture(bool fired)` with an empty default body, FR-08/FR-60). Add a header comment: implementations must return promptly and never block (NFR-03).
- [X] T012 [P] Create `test/test_keypad_core/fakes.h` with:
  - `FakeClock` (`set`, `advance`);
  - `ScriptedRandom` (returns a given `std::vector<uint32_t>` in order and fails the test if it runs out);
  - `SeededRandom` (xorshift32);
  - `RecordingSink`, which records `{op, key, mode, t}` using a `const FakeClock&` for `t` and has helpers `count(op, key)`, `last()` and `clear()`;
  - `RecordingLog`, which records switch changes and gesture events.

  Also create `test/test_keypad_core/test_main.cpp` with `setUp()`, `tearDown()` and `main()`. `main()` calls `UNITY_BEGIN()`, then `run_debouncer_tests()`, `run_single_mode_tests()`, `run_double_tap_tests()`, `run_gap_source_tests()`, `run_led_tests()`, `run_link_loss_tests()` and `run_boot_gesture_tests()`, then `UNITY_END()`. Define each of the seven in `test_main.cpp` as an empty **weak** stub, `__attribute__((weak)) void run_x_tests() {}`, so that later test files override them with a strong definition and nothing in `test_main.cpp` has to be edited again. Comment NFR-08.
- [X] T013 Write the debouncer tests in `test/test_keypad_core/test_debouncer.cpp`, defining `run_debouncer_tests()`. Cover each rule:
  - the first sample is accepted immediately with no edge event;
  - a change stable for `DEBOUNCE_MS` = 25 ms produces exactly one `Pressed` or `Released` edge, on the tick where 25 ms have elapsed (FR-51);
  - glitches of 1, 10 and 24 ms produce no edge and leave `stable` unchanged (FR-52);
  - bouncing (alternating every 3 ms for 20 ms, then stable) produces exactly one edge, 25 ms after the last change;
  - `rawPressStart` is reported on the first tick of a new press candidate;
  - behaviour is correct across the `uint32_t` millisecond wrap (start at `0xFFFFFFF0`).

  Run `pio test -e native` and confirm these tests fail (or fail to link). Comment NFR-08.
- [X] T014 Implement `lib/keypad_core/debouncer.h` and `debouncer.cpp` per data-model.md §1. Fields `stable`, `candidate` and `candidateSince`. Method `Edge update(bool raw, Ms now)` returns `None`, `Pressed` or `Released`; accessors `bool stable()` and `bool rawPressStarted()` (true only on the tick a press candidate appears). The first call accepts its sample as stable. Use wrap-safe `now - candidateSince >= debounceMs`. Comment FR-50, FR-51, FR-52. T013 must pass.
- [X] T015 Create `lib/keypad_core/keypad.h` and `keypad.cpp` with the `Inputs`, `Outputs`, `Timing` structs and `class Keypad` exactly as in contracts/core-interfaces.md "Top-level object". In this task `tick()` only runs four `Debouncer`s (btn[0..1], sw[0..1]) and returns `Outputs` with all LEDs false. Key channels, LEDs and the gesture are added by story tasks. Add a comment that `tick()` must be called every ≤ 2 ms (NFR-03).

### Device pipeline (input → core → HID task) and logging

- [X] T016 [P] Implement the non-blocking logger in `src/log.h` and `src/log.cpp` per contracts/serial-log.md:
  - a fixed array of 64 lines × 120 chars used as a single-consumer ring buffer;
  - `logf(level, tag, ms, fmt, ...)`, safe to call from any task (`portMUX` spinlock around the index update only);
  - formatting into the slot with `vsnprintf` before publishing it;
  - on a full buffer, drop the line and increment `droppedLines`; never wait;
  - a `log` FreeRTOS task (priority 1, core 1) that writes lines with `Serial.write` and emits `[<ms>] W SYS dropped=<n>` when lines were dropped;
  - level filtering against compile-time `LOG_LEVEL` (0 = E, 1 = W, 2 = I, 3 = D);
  - `logBegin()`, which starts `Serial.begin(115200)` and the task.

  Comment FR-60 ("MUST NOT block the input path").
- [X] T017 Implement `src/ble_hid_sink.h` and `src/ble_hid_sink.cpp` with four parts:
  1. `hidQueueCreate()` creates the FreeRTOS command queue (length 32). It is separate from the task so the input task can start, and post, before the BLE stack is up (FR-42).
  2. `class QueueHidSink : public kp::HidSink` posts `HidCommand {op, key, mode, tCore}` (data-model.md §8) to that queue with timeout 0. On overflow it logs `E SYS hid_queue_overflow`.
  3. `hidTaskStart(HijelHID_BLEKeyboard&)` creates the `hid` task (priority 6, core 1, stack 4096), which is the **only** code that calls the HID library after `setup()`. Each loop: `xQueueReceive` with a 10 ms timeout. For `KeyDown`/`KeyUp`, if `kb.isPaired()` is false, log `I KEY <1|2> <down|up> dropped (not ready)` and drop the command (FR-06); otherwise call `kb.press(KEY_1|KEY_2)` / `kb.release(...)` and log `I KEY <n> <down|up> mode=<single|double> t0=<tCore>`, using as the line timestamp `millis()` taken right after the call returns, when the report has been handed to the BLE stack. The difference between the timestamp and `t0` is the NFR-01 latency. `ReleaseAll` calls `kb.releaseAll()` and logs `I KEY release_all reason=link_lost`. `ClearBonds` and `Wake` stay as TODO stubs owned by T048 and T032.
  4. After each loop, compute `LinkState`: `Ready` if `kb.isPaired()`, else `Waiting` if `kb.isBonded()`, else `Pairing`. Publish it through a `std::atomic<kp::LinkState>` read by `getLinkState()`. The atomic starts as `Waiting` (slow blink) until the `hid` task publishes its first value, because the input task runs before the BLE stack is up (FR-43). On changes of `isConnected()`/`isPaired()`, log `I BLE connected`, `I BLE authenticated`, `I BLE disconnected`, and `I BLE advertising bonds=<n>` whenever the device is not connected (FR-60).

  Register the task with `esp_task_wdt_add(nullptr)` and call `esp_task_wdt_reset()` each loop (NFR-05).
- [X] T018 Implement `src/input_task.h` and `src/input_task.cpp`:
  - `class MillisClock : public kp::Clock` (returns `millis()`) and `class EspRandom : public kp::Random` (returns `esp_random()`; FR-32);
  - `class LogEventLog : public kp::EventLog`, which logs `I SW <1|2> <on|off>` (FR-60);
  - `inputTaskStart(...)` creates the `input` task (priority 5, core 1, stack 4096). It loops on `vTaskDelayUntil` with `pdMS_TO_TICKS(cfg::INPUT_PERIOD_MS)` (1 ms; NFR-03). Each tick it reads the four inputs with `digitalRead`, converting LOW → true (FR-50), calls `keypad.tick(inputs, getLinkState())`, and writes `Outputs` to the four LED pins with `digitalWrite`. `LED_BOARD` gets the same level as `LED_STATUS` (FR-43). It registers with the task watchdog and resets it every tick (NFR-05).

  The `Timing` struct is filled only from `cfg::` constants.
- [X] T019 Implement `src/main.cpp` `setup()` in this order, with requirement IDs in comments:
  1. `setCpuFrequencyMhz(cfg::CPU_FREQ_MHZ)` (NFR-12).
  2. `pinMode(OUTPUT)` and `digitalWrite(LOW)` on all four LED pins before anything else visible (FR-42).
  3. `pinMode(INPUT_PULLUP)` on both buttons and both switches (FR-50).
  4. `logBegin()`.
  5. Log the boot banner `I BOOT fw=<FW_VERSION> chip=<ESP.getChipModel()> rev=<ESP.getChipRevision()> cpu=<getCpuFrequencyMhz()>MHz`. Log `E BOOT cpu=<n>MHz expected=240MHz` if the readback is not 240 (FR-60, research R5).
  6. `hidQueueCreate()`, then `inputTaskStart(...)` with static `MillisClock`, `EspRandom`, `QueueHidSink`, `LogEventLog` and `Keypad` instances. The input task starts **before** the BLE stack, so the first tick sets the mode LEDs within a few ms of boot, not after `kb.begin()`, which can take hundreds of ms (FR-42, AT-12). Commands it posts before the `hid` task runs wait in the queue and are then dropped as not ready (FR-06).
  7. Construct a static `HijelHID_BLEKeyboard kb(cfg::DEVICE_NAME, cfg::MANUFACTURER, 100)` (FR-01, FR-02) with `kb.setLogLevel(HIDLogLevel::Off)` (research R12) and `kb.setSecurityMode(HIDSecurity::JustWorks)` (FR-03). Call `kb.begin()`.
  8. Log `I BOOT mac=<NimBLEDevice::getAddress().toString()>`.
  9. `hidTaskStart(kb)`.

  `loop()` calls `vTaskDelete(nullptr)` (research R7). Do not include `WiFi.h` (NFR-11).
- [X] T020 [P] Create `tools/keytest.html` per contracts/keytest-tool.md:
  - a single self-contained file with inline CSS and JS and no external resources;
  - capture `keydown`/`keyup` on `window` for `event.key` `1`/`2` (or `event.code` `Digit1`/`Digit2`), with `preventDefault()`;
  - timestamp from `event.timeStamp`, falling back to `performance.now()`;
  - a table with columns time (ms, 1 decimal), key, down/up, hold duration (on up rows), interval since the previous down of the same key (on down rows);
  - `event.repeat` rows marked "repeat", styled grey and excluded from statistics and from "previous down";
  - per-key statistics over same-key down→down intervals < 1000 ms: count, min, max, mean, population standard deviation (0.1 ms);
  - per-key pass hints: intervals outside [185, 415] ms counted in red, and holds outside 40 ± 15 ms counted;
  - a Clear button;
  - a "click here to focus" hint when `document.hasFocus()` is false.

  Comment FR-61, NFR-02.

**Checkpoint**: `pio test -e native` passes (debouncer). `pio run -e esp32dev` builds with no
warnings. On the board, the boot banner and `BLE advertising` appear in the serial monitor,
and the device pairs (no keys yet).

---

## Phase 3: User Story 1 — Pair and type `1` and `2` (Priority: P1) 🎯 MVP

**Goal**: The keypad pairs with Windows 11 and Linux and types `1`/`2` in single mode. A held
key is held on the host, and the host's autorepeat applies.

**Independent Test**: Both switches OFF. AT-01, AT-02, AT-04, AT-05, AT-14 on both OSes.

### Tests for User Story 1 (write first, must fail)

- [X] T021 [US1] Write single-mode tests in `test/test_keypad_core/test_single_mode.cpp`, defining `run_single_mode_tests()`. Drive `Keypad::tick` with `FakeClock` and `RecordingSink`, link `Ready`, both switches OFF:
  - a debounced press emits `keyDown(K1, Single)` on the same tick the debounce completes, and the release emits `keyUp(K1, Single)` (FR-20, NFR-01);
  - holding for 5000 ms emits no further calls, so the core makes no repeats (FR-20);
  - button 1 held while button 2 is pressed and released gives the call order `down K1, down K2, up K2, up K1` (FR-11);
  - a button pressed at the first tick emits nothing until it has been released and pressed again (FR-08, the "held at boot" rule);
  - 100 press/release cycles with 10 ms bounce on each edge give exactly 100 downs and 100 ups (FR-51, FR-52; mirrors AT-14);
  - with link `Waiting`, presses still emit calls, because dropping is the sink's job (FR-06, data-model.md §5).

### Implementation for User Story 1

- [X] T022 [US1] Implement `lib/keypad_core/key_channel.h` and `key_channel.cpp` with the states `Idle`, `SingleHeld` and `WaitRelease` from data-model.md §2. `KeyChannel(Key, HidSink&)`. `void onBoot(bool pressed)` sets `WaitRelease` if pressed, else `Idle`. `void step(Edge e, Mode mode, Ms now)` handles: `Idle` + `Pressed` with `Mode::Single` → `keyDown`, then `SingleHeld`; `SingleHeld` + `Released` → `keyUp`, then `Idle`; `WaitRelease` + `Released` → `Idle`. Track `buttonDown` in every state. Comment FR-10, FR-11, FR-20, FR-08. Leave clearly marked extension points for the double-tap states (T031) and link loss (T038).
- [X] T023 [US1] Wire two `KeyChannel`s (K1 ← btn[0], K2 ← btn[1]) into `Keypad::tick` in `lib/keypad_core/keypad.cpp`. On the first tick call `onBoot(debouncer.stable())`. On later ticks pass each button's edge with `Mode::Single` (T033 replaces this with the switch-derived mode). Comment FR-08, FR-11, FR-20. T021 must pass.
- [ ] T024 [US1] MANUAL: flash `pio run -e esp32dev -t upload`. With both switches OFF, run AT-01 (Windows 11), AT-02 (Linux), AT-04, AT-05 and AT-14 on both OSes. Record pass or fail with notes in `specs/001-ble-two-key-keypad/acceptance-results.md`: create it with a table `AT | OS | Date | Result | Notes`.

**Checkpoint**: MVP. A working two-key BLE keyboard on both OSes.

---

## Phase 4: User Story 2 — Double-tap mode with human-like timing (Priority: P1)

**Goal**: With a switch ON, one press sends two taps (hold 40 ms, gap uniform 200–400 ms
key-down to key-down). The mode LEDs follow the switches.

**Independent Test**: AT-06 to AT-12, using `tools/keytest.html` (T020).

### Tests for User Story 2 (write first, must fail)

- [X] T025 [P] [US2] Write gap tests in `test/test_keypad_core/test_gap_source.cpp`, defining `run_gap_source_tests()`:
  - with `ScriptedRandom`, values map into [200, 400] inclusive, and both 200 and 400 are reachable;
  - a value in the rejected tail (≥ `0xFFFFFFFF - (0xFFFFFFFF % 201)`, computed in `uint64_t`) is discarded and the next value is used;
  - with `SeededRandom` (fixed seed), 201 000 draws are all within [200, 400], and a χ² statistic over the 201 bins is below 268, the p = 0.001 critical value for 200 degrees of freedom (FR-32).
- [X] T026 [US2] Write double-tap tests in `test/test_keypad_core/test_double_tap.cpp`, defining `run_double_tap_tests()`. Use link `Ready`, switch 1 ON, and `ScriptedRandom` giving gap 300 unless noted. Check:
  - press at t → `down K1 Double` at t, `up` at t+40, `down` at t+300, `up` at t+340: exactly 4 calls with exact times (FR-30, FR-31, FR-32);
  - the gap equals the drawn value at both extremes 200 and 400;
  - holding the button 3000 ms gives still exactly 4 calls, and releasing at t+10 changes nothing (FR-33);
  - a second press at t+150 gives still exactly 4 calls (FR-34), and a press at t+400 (after the sequence) starts a new sequence;
  - button 2 in single mode, held during the button 1 sequence, gives all calls for both keys with no interference (FR-11);
  - switch 1 turned OFF at t+100 still completes 4 calls, and a button held past the end produces no single-mode `keyDown` (FR-35);
  - in single mode with K1 held, switch 1 turned ON gives `keyUp(K1)` on the tick the switch debounce completes, and no sequence starts until the button has been released and pressed again (FR-21);
  - mode is sampled at the press edge, so a switch change during the button's debounce window uses the mode at the confirmed edge.
- [X] T027 [P] [US2] Write mode-LED tests in `test/test_keypad_core/test_leds.cpp`, defining `run_led_tests()` (the status-LED tests are added by T044):
  - `Outputs.modeLed[n]` equals the debounced `sw[n]` in each of `Pairing`, `Waiting` and `Ready` (FR-41);
  - on the first tick `modeLed` already reflects the first switch sample (FR-42);
  - a 20 ms switch glitch does not change `modeLed` (FR-52);
  - a confirmed change is reflected within 25 ms of the raw change, which is ≤ 50 ms (FR-40, FR-41);
  - each debounced switch change calls `EventLog::switchChanged` exactly once (FR-60).

### Implementation for User Story 2

- [X] T028 [P] [US2] Implement `lib/keypad_core/gap_source.h` and `gap_source.cpp` per data-model.md §3. `GapSource(Random&, Ms min, Ms max)`; `Ms draw()` uses rejection sampling: `range = max - min + 1`; `limit = 2^32 - (2^32 % range)`, computed in `uint64_t`; redraw while `r >= limit`; return `min + r % range`. Comment FR-32. T025 must pass.
- [X] T029 [US2] Patch P4 in `lib/HijelHID_BLEKeyboard/src/HijelHID_BLEKeyboard.cpp` and `.h` (research R1, P4):
  - in `_sendKeyReport()`, delete the whole `needsPrime` block (the all-zero report and `delay(50)`), keep the notify retry loop, and keep updating `_lastReportMs`;
  - add a public `void wakeLink();` that, when `_connected` and `millis() - _lastReportMs >= HID_WINDOWS_PRIME_MS`, calls `_pKeyboardInput->setValue(_keyReport, HID_KEYBOARD_REPORT_SIZE)` and `notify()` once, without a delay, and updates `_lastReportMs`.

  Mark every change with `// DOTAKEYPAD P4 (NFR-01, NFR-02)`. Save the diff against the pristine commit as `lib/HijelHID_BLEKeyboard/patches/P4-nonblocking-priming.patch` and add a row to `UPSTREAM.md`.
- [X] T030 [US2] MANUAL: run spike step S5 (research R9; NFR-01, NFR-02, NFR-04). Build `[env:esp32dev]` with P4 and with `cfg::WAKE_ON_RAW_PRESS = false`. On Windows 11, with `tools/keytest.html`, wait 1 s, 5 s and 30 s before a press, 20 times each, in single and in double-tap mode, and count lost first key-downs. Record the result in `research.md` "Spike results". If any loss occurs, set `WAKE_ON_RAW_PRESS = true` in `include/config.h` and do T032; otherwise mark T032 "not needed (S5: no loss)".
- [X] T031 [US2] Extend `lib/keypad_core/key_channel.cpp` with the states `Tap1Down`, `Gap` and `Tap2Down`, following the data-model.md §2 table exactly:
  - `Idle` + `Pressed` with `Mode::Double` → `keyDown`, `t0 = now`, `gapMs = gap.draw()`, go to `Tap1Down`;
  - `now - t0 >= TAP_HOLD_MS` → `keyUp`, go to `Gap`;
  - `now - t0 >= gapMs` → `keyDown`, go to `Tap2Down`;
  - `now - t0 >= gapMs + TAP_HOLD_MS` → `keyUp`, go to `WaitRelease` if `buttonDown`, else `Idle`;
  - during a sequence, `Pressed`/`Released` only update `buttonDown`, and switch changes are ignored;
  - `SingleHeld` + mode becomes `Double` → `keyUp`, go to `WaitRelease`.

  Add a time-driven `void poll(Ms now)` called every tick so deadlines fire without edges. Comment FR-21, FR-30–FR-35. T026 must pass.
- [X] T032 [US2] **Not needed (S5: no loss, T030, 2026-12-03).** (Only if T030 found loss.) Add a test to `test/test_keypad_core/test_double_tap.cpp`: with `Timing.wakeOnRawPress = true`, `HidSink::wake()` is called once on the tick a press candidate first appears for a channel in `Idle`, and never in other states or when the flag is false. Then implement it in `lib/keypad_core/key_channel.cpp` using `Debouncer::rawPressStarted()`. In `src/ble_hid_sink.cpp`, handle `Wake` by calling `kb.wakeLink()` (research R9). Comment NFR-01, NFR-02.
- [X] T033 [US2] Update `lib/keypad_core/keypad.cpp`:
  - derive each channel's mode from its debounced switch (`sw[n]` true → `Mode::Double`), sampled when the channel processes a `Pressed` edge;
  - notify `SingleHeld` channels when their switch's debounced state changes (FR-21);
  - call `poll(now)` on both channels every tick;
  - own a `GapSource` built from `Timing.gapMin` and `gapMax`;
  - set `Outputs.modeLed[n] = sw[n].stable()` every tick in every `LinkState` (FR-41, FR-42);
  - call `EventLog::switchChanged` on each debounced switch edge.

  T026 and T027 must pass.
- [ ] T034 [US2] MANUAL: flash and run AT-06, AT-07, AT-08, AT-09, AT-10, AT-11 and AT-12 on Windows 11 and Linux, with `tools/keytest.html` for AT-06. Also check on the device, from the serial `KEY` lines: NFR-02, the tap hold and the key-down-to-key-down gap are within ±5 ms of target; and NFR-01, every line's timestamp minus its `t0` is ≤ 5 ms (single and double mode). Record the results in `specs/001-ble-two-key-keypad/acceptance-results.md`, including AT-06's min, max, mean and standard deviation.

**Checkpoint**: US1 and US2 both pass. Double-tap timing is verified on both hosts.

---

## Phase 5: User Story 3 — Always connected, always responsive (Priority: P2)

**Goal**: Maximum TX power, a fast link that never slows down, no modem sleep, 240 MHz, no
stuck keys after a link loss, automatic reconnect, and 8 h stability.

**Independent Test**: AT-03, AT-13, AT-15, AT-17, AT-18, AT-21.

### Tests for User Story 3 (write first, must fail)

- [X] T035 [US3] Write link-loss tests in `test/test_keypad_core/test_link_loss.cpp`, defining `run_link_loss_tests()`:
  - link goes from `Ready` to `Waiting` during `Gap` → exactly one `releaseAll()`, no further calls from that sequence, and the channel waits for release before a new press works (FR-36, FR-07);
  - the same happens during `Tap1Down` and `Tap2Down`;
  - single mode with K1 held, then link lost → one `releaseAll()`, and after the link returns to `Ready` with the button still held, no `keyDown` until it has been released and pressed again (FR-07; mirrors AT-13);
  - `Ready → Pairing` also counts as link lost;
  - `Waiting → Pairing` and `Pairing → Waiting` do **not** call `releaseAll()`;
  - two link losses give two `releaseAll()` calls, one per transition.

### Implementation for User Story 3

- [X] T036 [US3] Patch P2 and P3 in `lib/HijelHID_BLEKeyboard/src/HijelHID_BLEKeyboard.h` and `.cpp` (research R1, FR-09, FR-60, NFR-07):
  - Add the public API `void setLinkPolicy(uint16_t itvlUnits, uint16_t latency, uint16_t timeoutUnits, uint8_t maxRetries);`, to be called before `begin()`. It stores the four values in members; every connection-parameter request in the library uses only these members. The library's own `HID_CONN_TIMEOUT`, `HID_ACTIVE_MAX_RETRIES` and interval defaults are no longer used for requests. The firmware passes the `cfg::CONN_*` values, so `include/config.h` stays the only source (Constitution VI).
  - In `press()`, `release()` and the consumer overloads, remove the calls to `_checkActiveApplied()` and `_startIdleTimer()`.
  - Make `_checkActiveApplied()` unused: delete it with the 15 ms and "last good" fallbacks, and delete the `_firstKeyLinkCheck` block with its `delay(HID_IDLE_WAKE_PAUSE_MS)`.
  - Add `void onConnParamsUpdate(NimBLEConnInfo& connInfo) override;` to `KBServerCallbacks`, forwarding to a new private `_onConnParamsUpdate(uint16_t handle, uint16_t itvl, uint16_t latency, uint16_t timeout)`. It runs on the NimBLE host task. It first invokes the user callback (P3). Then, if `handle == _connHandle` and (`itvl > policy interval || latency > policy latency`) and `_activeRetries < policy maxRetries`, it increments `_activeRetries` and requests the policy values again. A granted supervision timeout that differs from the request does **not** trigger a re-request by itself, because it is not a slower link; it is logged through the callback (FR-09).
  - In `_onAuthComplete(success)`, keep the single request with the policy values and reset `_activeRetries = 0`. Then invoke the user callback with the current parameters from `ble_gap_conn_find`.
  - In `onConnect`, also invoke the user callback once with the parameters from `connInfo` (retry 0), so the parameters are logged "at connect" as FR-60 requires, not only after authentication.
  - Add the public API `using ConnParamsCallback = void (*)(uint16_t itvlUnits, uint16_t latency, uint16_t timeoutUnits, uint8_t retry); void setConnParamsCallback(ConnParamsCallback cb);` (P3).
  - The library must never request an interval above the policy interval or a latency above the policy latency.

  Mark the changes with `// DOTAKEYPAD P2 (FR-09)` and `// DOTAKEYPAD P3 (FR-60)`. Save the diffs as `patches/P2-fast-link-policy.patch` and `patches/P3-conn-params-callback.patch`, and update `UPSTREAM.md`.
- [X] T037 [US3] Patch P5 in `lib/HijelHID_BLEKeyboard/src/HijelHID_BLEKeyboard.h` and `.cpp` (research R1, R6, FR-05, NFR-07, NFR-12):
  - add the public API `void setTxPowerLevel(esp_power_level_t level);`. It stores the level and, once NimBLE is initialised, calls `NimBLEDevice::setPowerLevel(level, ESP_BLE_PWR_TYPE_ADV)`, `(…, ESP_BLE_PWR_TYPE_SCAN)` and `(…, ESP_BLE_PWR_TYPE_DEFAULT)`. `begin()` applies the stored level right after `NimBLEDevice::init()`. Fix the upstream `setTxPower()` the same way (it calls `NimBLEDevice::setPower()`, which takes dBm), so no path sets the wrong power;
  - add the public API `void setAdvertisingInterval(uint16_t minUnits, uint16_t maxUnits);`, called before `begin()`. `begin()` passes the stored values to `pAdv->setMinInterval()` and `pAdv->setMaxInterval()`, replacing the upstream `0x20`/`0x40`;
  - in `begin()`, replace `pAdv->setPreferredParams(0x10, 0x20)` with the policy interval from `setLinkPolicy()` (T036) for both arguments.

  No radio number is hard-coded in the library: the firmware passes `cfg::TX_POWER_LEVEL`, `cfg::ADV_INTERVAL_MIN_UNITS`, `cfg::ADV_INTERVAL_MAX_UNITS` and `cfg::CONN_INTERVAL_UNITS` (Constitution VI). Mark the changes with `// DOTAKEYPAD P5`. Save the diff as `patches/P5-radio-maximum.patch` and update `UPSTREAM.md`.
- [X] T038 [US3] Implement link-loss handling in `lib/keypad_core/keypad.cpp` and `key_channel.cpp`. `Keypad` remembers the previous `LinkState`. On a `Ready → (Waiting|Pairing)` transition it calls `HidSink::releaseAll()` once, then `KeyChannel::cancel()` on both channels. `cancel()` sets the state to `WaitRelease` if `buttonDown`, else `Idle`, and emits nothing. Comment FR-07, FR-36. T035 must pass, and all earlier tests stay green.
- [X] T039 [US3] Implement `src/radio.h` and `src/radio.cpp` with two functions, and call them from `src/main.cpp` around `kb.begin()` (T019 step 7). Use only `cfg::` constants (NFR-07):
  - `radioPreBegin(kb)`, called right before `kb.begin()`: `kb.setTxPowerLevel(cfg::TX_POWER_LEVEL)`, `kb.setLinkPolicy(cfg::CONN_INTERVAL_UNITS, cfg::CONN_LATENCY, cfg::CONN_TIMEOUT_UNITS, cfg::CONN_MAX_REREQUESTS)`, `kb.setAdvertisingInterval(cfg::ADV_INTERVAL_MIN_UNITS, cfg::ADV_INTERVAL_MAX_UNITS)` and `kb.setConnParamsCallback(onConnParams)` (FR-05, FR-09, NFR-12);
  - `onConnParams` only formats into the log ring buffer `I CONN interval=<x.xx>ms latency=<n> timeout=<n>ms`, at W level if the interval is above `cfg::CONN_INTERVAL_UNITS` or the latency is above `cfg::CONN_LATENCY`, plus `W CONN slower link, re-request <retry>/<cfg::CONN_MAX_REREQUESTS>` when `retry > 0` (FR-09, FR-60);
  - `radioPostBegin(kb)`, called right after `kb.begin()`: read `NimBLEDevice::getPowerLevel()` for ADV, SCAN and DEFAULT and log `I BOOT tx adv=P<n> scan=P<n> default=P<n>`, or `E BOOT tx …` if any value differs from `cfg::TX_POWER_LEVEL` (FR-05, research R6). Then call `esp_bt_sleep_disable()` and log `I BOOT modem_sleep=off (esp_bt_sleep_disable=<esp_err_to_name>)`, at W level if the result is neither `ESP_OK` nor `ESP_ERR_NOT_SUPPORTED` (NFR-12, research R4);
  - a compile-time guard at the top of `radio.cpp`: `#include "sdkconfig.h"` and `#if defined(CONFIG_BTDM_CTRL_MODEM_SLEEP) && CONFIG_BTDM_CTRL_MODEM_SLEEP` → `#error "Bluetooth modem sleep is compiled in (NFR-12, Constitution IV)"`. The build then fails if the `custom_sdkconfig` setting is ever lost;
  - after authentication, the `hid` task logs `I CONN tx=P<n>` from `esp_ble_tx_power_get(ESP_BLE_PWR_TYPE_CONN_HDL0)` (`E` if it differs from `cfg::TX_POWER_LEVEL`).

- [X] T040 [US3] In `src/ble_hid_sink.cpp`, make sure the `hid` task drops `KeyDown`/`KeyUp` commands that arrive while not `isPaired()` (FR-06), handles the core's `ReleaseAll` (FR-07), and logs `I BLE disconnected` followed by `I BLE advertising bonds=<n>` after a disconnect. The library restarts advertising itself, with no timeout, so a bonded host reconnects with no user action (FR-04, NFR-06, NFR-12). Confirm by code reading that `NimBLEDevice::startAdvertising()` is called with the default duration 0 (forever) in the vendored library, and note the finding in `research.md`.
- [X] T041 [US3] MANUAL: run spike step S6b with the full firmware (P1–P5; FR-05, FR-09, NFR-04, NFR-12). Connect to Windows 11 and to Linux, leave idle 60 s, and check that the log shows the `CONN … latency=0` lines from connect and authentication and no further `CONN` line while idle. Compare with the unpatched baseline from T008 and the P1-only result from T010, and record S4 "after": TX readback `P9` on ADV, SCAN, DEFAULT and the connection. Write both into `research.md` "Spike results".
- [ ] T042 [US3] MANUAL (FR-04, FR-07, NFR-04, NFR-05, NFR-06, NFR-12): run AT-03, AT-13, AT-15, AT-21 and AT-17 on Windows 11 and Linux, then start AT-18 (8 h soak; AT-04 and AT-06 at the start and the end; check that `millis` in the last log line shows no reset). Record everything in `specs/001-ble-two-key-keypad/acceptance-results.md`.

**Checkpoint**: Full-power behaviour verified in the logs. Link robustness tests pass.

---

## Phase 6: User Story 4 — See Bluetooth state and reset pairing (Priority: P3)

**Goal**: The status LED shows pairing, waiting or connected. Holding both buttons for 3 s at
power-up clears the bonds.

**Independent Test**: AT-20, AT-16.

### Tests for User Story 4 (write first, must fail)

- [X] T043 [P] [US4] Write boot-gesture tests in `test/test_keypad_core/test_boot_gesture.cpp`, defining `run_boot_gesture_tests()`:
  - both buttons pressed from the first tick and held → exactly one `clearBonds()` on the tick where `now - boot >= 3000` (FR-08);
  - released at 2999 ms (either button) → no `clearBonds()` ever, and the bonds are kept;
  - only one button held at boot → no `clearBonds()`;
  - both buttons pressed at 100 ms rather than at boot → no `clearBonds()`;
  - no `keyDown` or `keyUp` for either button during or after the gesture until each has been released and pressed again (FR-08);
  - `Outputs.statusLed` switches to the fast pattern on the tick the gesture fires, even while `LinkState` is still `Waiting` (FR-08, FR-43).
- [X] T044 [US4] Add status-LED tests to `test/test_keypad_core/test_leds.cpp` inside `run_led_tests()`:
  - `Pairing` → on 125 ms / off 125 ms, `Waiting` → on 500 ms / off 500 ms, `Ready` → always on, each checked over 3 full periods (FR-43);
  - on any `LinkState` change the LED is on in the same tick and the new pattern starts from that tick, so the change is visible within ≤ 100 ms (FR-43);
  - the pattern does not depend on the switches.

### Implementation for User Story 4

- [X] T045 [P] [US4] Implement `lib/keypad_core/led_logic.h` and `led_logic.cpp` (`StatusLed`) per data-model.md §6. Fields `pattern` and `phaseStart`. `bool update(LinkState, bool forcePairing, Ms now)`: the pattern is `FastBlink` if `forcePairing` or `Pairing`, `SlowBlink` if `Waiting`, `On` if `Ready`. On a pattern change, `phaseStart = now`. Level = `((now - phaseStart) / half) % 2 == 0`, with half = 125 or 500 ms from `Timing`. Comment FR-43.
- [X] T046 [P] [US4] Implement `lib/keypad_core/boot_gesture.h` and `boot_gesture.cpp` per data-model.md §7. States `Armed`, `Holding`, `Fired`, `Aborted`. `void onBoot(bool btn1, bool btn2, Ms now)`. `bool step(Edge e1, Edge e2, Ms now)` returns true exactly once, when the gesture fires. `bool fired()`. Comment FR-08.
- [X] T047 [US4] Wire `StatusLed` and `BootGesture` into `lib/keypad_core/keypad.cpp`. On the first tick call `gesture.onBoot(...)` with the stable button states. Each tick, if `gesture.step(...)` returns true, call `HidSink::clearBonds()`. Set `Outputs.statusLed = statusLed.update(link, gesture.fired(), now)`. Once the link next reaches `Ready`, stop forcing pairing (forcePairing = `fired && link != Ready`, latched until first `Ready`). Comment FR-08, FR-43. T043 and T044 must pass.
- [X] T048 [US4] In `src/ble_hid_sink.cpp`, handle the `ClearBonds` command by calling `kb.clearBonds()`. This also unpairs a host that reconnected during the 3 s, and restarts advertising (research R11). Log `I GEST bonds_cleared`. In `lib/keypad_core/keypad.cpp`, call `EventLog::gesture(fired)` (declared in T011) when the gesture fires or aborts, and implement it in `LogEventLog` (`src/input_task.cpp`) so it logs `I GEST bonds_cleared` or `I GEST aborted`. Comment FR-08, FR-60.
- [ ] T049 [US4] MANUAL: run AT-20 and AT-16 on Windows 11 and Linux. Check that `LED_BOARD` mirrors `LED_STATUS` throughout. Record the results in `specs/001-ble-two-key-keypad/acceptance-results.md`.

**Checkpoint**: The status LED and pairing reset work, and earlier stories still pass.

---

## Phase 7: User Story 5 — Verify timing and diagnose problems (Priority: P3)

**Goal**: The serial log matches contracts/serial-log.md completely. The timing page
(delivered in T020) is validated in every supported browser.

**Independent Test**: AT-19, plus the keytest browser matrix.

- [X] T050 [US5] Audit `src/log.cpp`, `src/main.cpp`, `src/radio.cpp`, `src/ble_hid_sink.cpp` and `src/input_task.cpp` against every row of the "Required lines" table in `specs/001-ble-two-key-keypad/contracts/serial-log.md`, and add any missing line. In particular:
  - the boot banner includes `fw`, `chip`, `rev`, `cpu` and `mac`;
  - the `[<ms>]` timestamp is the event time passed by the producer, not the print time, zero-padded to 9;
  - `SYS dropped=<n>` appears after an overflow;
  - with `-DLOG_LEVEL=1`, I-level lines disappear.

  No string anywhere may contain `sleep` except the `modem_sleep=off` boot line (AT-21). Comment FR-60.
- [ ] T051 [P] [US5] MANUAL: open `tools/keytest.html` from disk in current Chrome, Firefox and Edge on Windows 11 and Linux, and in Safari and Chrome on macOS. In each, press `1` and `2`, hold one key to trigger autorepeat, and press Clear. Confirm that repeat rows are marked and excluded, the statistics update, and nothing is typed into the page (FR-61). Record the matrix in `specs/001-ble-two-key-keypad/acceptance-results.md`.
- [ ] T052 [US5] MANUAL: run AT-19. Capture the serial log during AT-01 to AT-06 into `specs/001-ble-two-key-keypad/logs/at19-<os>.log` and confirm that every BLE, key and switch event is present with timestamps. Record the result in `acceptance-results.md`.

**Checkpoint**: All five stories are complete.

---

## Phase 8: Polish & Cross-Cutting Concerns

- [X] T053 [P] Create `tools/check.sh` (zsh/sh, executable) running the static compliance checks from quickstart.md §5. It exits non-zero on the first failure:
  - no power-saving APIs in `src`, `lib/keypad_core` or `include`;
  - no `delay(`, `.tap(` or `.print(` in `lib/keypad_core` or `src/input_task.cpp`;
  - no `#include` of Arduino, FreeRTOS, `esp_` or NimBLE headers in `lib/keypad_core`;
  - no `WiFi` in `src` or `include`;
  - no numeric literal GPIO numbers in `src/` (`grep -nE 'pinMode\( *[0-9]|digital(Read|Write)\( *[0-9]'`);
  - the generated sdkconfig (path recorded in T007) contains `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set` (NFR-12, Constitution IV);
  - every `FR-`/`NFR-` ID in `specs/001-ble-two-key-keypad/spec.md` appears at least once in `src/`, `lib/keypad_core/`, `lib/HijelHID_BLEKeyboard/src/`, `include/`, `tools/`, `test/` or `platformio.ini` (Constitution Principle I). `library.json` cannot hold comments, so NFR-09 is carried by the comment in `platformio.ini` (T001).
- [X] T054 Verify the vendored library patches reproduce. In a scratch clone of upstream `920dab5`, `git apply` P1, P4, P2, P3 and P5 (in the order they were made) from `lib/HijelHID_BLEKeyboard/patches/` in order, and `diff -r` the result against `lib/HijelHID_BLEKeyboard/src/`. They must be identical. Fix the patch files if not (NFR-10, research R1).
- [X] T055 Remove the spike: delete `src/spike/` and `[env:spike]` from `platformio.ini`, and remove `-<spike/>` from `[env:esp32dev]` `build_src_filter`. Confirm that `pio run -e esp32dev` still builds with zero warnings and `pio test -e native` passes.
- [X] T056 Update `specs/001-ble-two-key-keypad/plan.md`: re-check the Constitution Check table against the implemented code and the spike results (R4 and R9 branches taken, P4 `wakeLink` used or not). Update Complexity Tracking if any patch changed scope.
- [ ] T057 MANUAL: final regression. Run the full AT-01–AT-21 matrix on Windows 11 and Linux with the final build (AT-18 may reuse T042's soak if the firmware is unchanged since then). Finish `specs/001-ble-two-key-keypad/acceptance-results.md` with the firmware version and commit hash. Run `tools/check.sh`, `pio test -e native` and `pio run -e esp32dev` as the final merge gates (Constitution workflow gate 4).

---

## Dependencies & Execution Order

### Phase Dependencies

- **Phase 1 Setup**: no dependencies. T001 pins every version, including the native test
  environment. T005 must be committed before any patch task (T009, T029, T036, T037).
- **Phase 2 Foundational**: depends on Phase 1. **Spike gates, in order**: T007 (hybrid build
  and sdkconfig; if it fails, stop for a decision), T008 (S1 pairing; if it fails, switch to
  fallback 1), T009 → T010 (S6a with and without P1; the library decision goes into plan.md).
  Then T011 and T012 come before T013; T013 → T014 (test first). T015 needs T014. T017 needs
  T011 and T016. T018 needs T015 and T017. T019 needs T016–T018.
- **Phase 3 US1**: depends on Phase 2.
- **Phase 4 US2**: depends on US1: T031 extends `key_channel.cpp` from T022, and T033 extends
  T023. T030 needs T029. T032 needs T030.
- **Phase 5 US3**: depends on US1. T038 extends `key_channel.cpp` and `keypad.cpp`, so do it
  after T031 and T033 if US2 is already in progress. T036 → T037 are sequential (same library
  file, and P5 uses the policy interval from P2). T039 needs T036 and T037.
- **Phase 6 US4**: depends on Phase 2 and US1 (`keypad.cpp`). T045 and T046 are independent
  new files.
- **Phase 7 US5**: T050 depends on US1–US4 code being present. T051 depends only on T020.
- **Phase 8 Polish**: after all stories. T055 only after T041 (the last spike measurement).

### User Story Dependencies

```text
Setup → Foundational(T007/T008/T010 gates) → US1 (MVP) ─┬─> US2 ─┐
                                                         ├─> US3 ─┼─> US5 → Polish
                                                         └─> US4 ─┘
```

US2, US3 and US4 each touch `lib/keypad_core/keypad.cpp` and `key_channel.cpp`, so their
*implementation* tasks that edit those files must run one after another in this order:
T031/T033 → T038 → T047. Their test tasks and their new-file tasks can run in parallel.

### Within Each User Story

- Unity tests first (they must fail), then the core implementation, then the device wiring,
  then the MANUAL acceptance run.
- Library patches are saved as `.patch` files right after each edit.

### Parallel Opportunities

- Phase 1: T002, T003, T004 in parallel, after T001.
- Phase 2: after the spike gates, T011, T012, T016 and T020 in parallel.
- US2: T025 and T027 (tests in different files) and T028 in parallel. T029 (library) can run
  alongside the core tasks.
- US3: T035 (core test) can run alongside T036–T037 (library patches).
- US4: T043 and T044 can be written in parallel with T045 and T046.
- US5: T051 can run any time after T020.
- Polish: T053 can run alongside T054.

---

## Parallel Example: User Story 2

```bash
# Tests and the independent gap module together:
Task: "T025 Write gap tests in test/test_keypad_core/test_gap_source.cpp"
Task: "T027 Write mode-LED tests in test/test_keypad_core/test_leds.cpp"
Task: "T028 Implement lib/keypad_core/gap_source.h/.cpp"
# Library work in parallel with the core state machine:
Task: "T029 Patch P4 in lib/HijelHID_BLEKeyboard/src/HijelHID_BLEKeyboard.cpp"
Task: "T031 Extend lib/keypad_core/key_channel.cpp with double-tap states"
```

## Parallel Example: User Story 3

```bash
Task: "T035 Write link-loss tests in test/test_keypad_core/test_link_loss.cpp"
Task: "T036 Patch P2 and P3 in lib/HijelHID_BLEKeyboard/src/"   # then T037 (P5)
```

## Parallel Example: User Story 4

```bash
Task: "T043 Write boot-gesture tests in test/test_keypad_core/test_boot_gesture.cpp"
Task: "T045 Implement lib/keypad_core/led_logic.h/.cpp"
Task: "T046 Implement lib/keypad_core/boot_gesture.h/.cpp"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 Setup (T001–T005).
2. Phase 2 Foundational (T006–T020). **Stop at T007, T008 or T010** if a spike gate fails.
3. Phase 3 US1 (T021–T024).
4. **STOP and VALIDATE**: AT-01, AT-02, AT-04, AT-05, AT-14 on both OSes. Result: a working
   two-key BLE keyboard.

### Incremental Delivery

1. US2: double tap and mode LEDs. This is the product's purpose, so it comes right after the
   MVP.
2. US3: full-power link and robustness. This is where the patches that fix FR-05 and FR-09
   land (P1 for NFR-04 is already in from the spike), so AT-15, AT-17 and AT-21 are only
   meaningful after it.
3. US4: status LED and pairing reset.
4. US5: log completeness and the browser matrix.
5. Polish and the final regression on both OSes.

### Notes

- [P] = different files and no dependency on an unfinished task.
- Commit after each task or logical group. Library patch tasks commit the source change and
  its `.patch` file together.
- MANUAL tasks need the board and a host. An agent stops there, asks the person to run them,
  and records the reported results.
- Every requirement ID listed in a task must appear in the code comments it produces
  (checked by T053).

---

## Phase 9: Convergence

**Purpose**: Apply requirements v1.6 decision D17 (FR-32 gap narrowed from [200, 400] to
[100, 250] ms; NFR-02 host window [85, 265] ms; AT-06 guidance min < 140, max > 210).
These tasks supersede the old values quoted in T003, T020 ([185, 415] window), T025, T026,
T034 and the Phase 4 goal (200–400 ms).

- [X] T058 [US2] Update `test/test_keypad_core/test_gap_source.cpp` per FR-32, D17, Constitution II (contradicts): add `test_gap_limits_match_fr32` asserting `cfg::DOUBLE_GAP_MIN_MS == 100` and `cfg::DOUBLE_GAP_MAX_MS == 250` (fails until T060); replace the comments that quote 201 bins and 200→400 with values derived from `RANGE`; draw `1000 * RANGE` values instead of 201 000; replace the χ² cutoff 268 with the p = 0.001 critical value for `RANGE − 1` degrees of freedom (≈ 209.3 for 150 dof, e.g. Wilson–Hilferty with z = 3.090, computed in the test). Register the new test in `run_gap_source_tests()`.
- [X] T059 [US2] Update `test/test_keypad_core/test_double_tap.cpp` and `test/test_keypad_core/test_link_loss.cpp` per FR-30–FR-36, NFR-08 (contradicts): `rawForGap(300)` is outside [100, 250] and wraps to 149 ms. Use gap 200 instead and re-derive every dependent time, keeping each test's intent: in `test_other_key_independent` key 2 still releases on the tick of key 1's tap-2 key-down (t + 200); in `test_press_during_sequence_ignored_and_after_starts_new` the press at t + 150 still falls inside the sequence (ends t + 240) and the second sequence uses an in-range gap; in `test_link_loss.cpp` `test_loss_during_tap2` must hit tap 2's down window [325, 365) (e.g. 340), and the `startSequence` comment must say gap 200. Keep `test_gap_extremes` based on `cfg::` limits.
- [X] T060 [US2] Set `cfg::DOUBLE_GAP_MIN_MS = 100` and `cfg::DOUBLE_GAP_MAX_MS = 250` in `include/config.h` per FR-32, D17 (contradicts), with comments `FR-32, D17`. The existing `static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS)` must still pass. T058 and T059 must pass with `pio test -e native`.
- [X] T061 [P] [US5] Update `tools/keytest.html` per NFR-02, FR-61, D17 (contradicts): `GAP_MIN = 85, GAP_MAX = 265` with the comment "host window for the 100-250 ms gap (AT-06, D17)", and the lead text "[85, 265] ms".
- [X] T062 Run the merge gates per Constitution workflow gate 4 (partial): `pio run -e esp32dev` with zero warnings in project code, `pio test -e native` all green, `tools/check.sh`, and confirm FR-32 and D17 appear in code comments and in this file.
- [X] T063 [US2] MANUAL: flash the T060 build and re-run AT-06 on Windows 11 and Linux per AT-06, SC-003, NFR-02 (partial). Host guidance (D15, D17): intervals in [85, 265] ms, min < 140, max > 210, σ > 30, holds 40 ± 15 ms. Binding: every device-log gap in [100, 250] ms and every hold 40 ± 5 ms. Replace the AT-06 row in `specs/001-ble-two-key-keypad/acceptance-results.md` (the earlier PASS was measured against [200, 400]) and save the logs under `logs/`.
- [ ] T064 [US2] MANUAL (superseded by T075 under D18; do not run separately): re-run AT-15 on Windows 11 with the T060 build per AT-15, SC-004, NFR-04 (partial): 10 presses each after ≥ 30 s idle, exactly `11` each, device gaps in [100, 250] ms, no `CONN` slowdown. Update the AT-15 row in `acceptance-results.md` (the earlier evidence predates D17).
- [X] T065 [P] [US5] Add a "Copy rows" button to `tools/keytest.html` per FR-61 and contracts/keytest-tool.md "Copy rows": copy all rows as tab-separated text with a header, falling back to `execCommand("copy")` and then to a read-only text box; Clear also clears the copy state. Purpose: per-tap host data to diagnose the ~55–65 ms host-side shortening seen in AT-06 on Windows (acceptance-results.md). Verified in headless Chrome: row content, repeat rows, fallback path, Clear.

---

## Phase 10: Convergence D18

**Purpose**: Apply requirements v1.7 decision D18: FR-32 gap narrowed from [100, 250] to
[50, 100] ms; FR-31 `TAP_HOLD_MS` shortened from 40 to 25 ms; NFR-02 host window [35, 115] ms;
AT-06 guidance min < 65, max > 85, σ > 10, holds 25 ± 15 ms (binding: device gaps in [50, 100],
holds 25 ± 5 ms); AT-08 reworded; AT-15 interval [35, 115]; known limitation KL1 (Windows
first-report delay after idle; Linux is the primary host). Design impact: plan.md
"Amendment D18: design impact". These tasks supersede the D17 values quoted in T058–T064 and
the 40 ms hold quoted in earlier phases.

**Order**: T066 and T067 first (tests fail or do not compile), then T068 (all tests pass).
T069–T071 can run in parallel with each other at any time. T072 after T066–T071. MANUAL
T073–T075 after T072, on the T068 build. `pio` is `~/.platformio/penv/bin/pio` on the dev Mac
if it is not on `PATH`.

- [X] T066 [US2] Update `test/test_keypad_core/test_gap_source.cpp` per FR-31, FR-32, D18, Constitution II (contradicts): `test_gap_limits_match_fr32` asserts `cfg::DOUBLE_GAP_MIN_MS == 50` and `cfg::DOUBLE_GAP_MAX_MS == 100`; add `test_tap_hold_matches_fr31` asserting `cfg::TAP_HOLD_MS == 25` and register it in `run_gap_source_tests()` next to the limits test. Update every D17 comment: the file header (`D17` → `D18`), the `RANGE` comment (line 21, `// 51 for [50, 100] (D18)`), the limits-test comment (line 25, `// FR-32, D18: the configured limits are [50, 100] ms.`) and the χ² comment example to "~86.7 for 50 dof" (51 bins); the cutoff stays computed from `RANGE`. Both tests fail until T068. Done 2026-12-04: also `test_values_map_into_range_and_both_ends_reachable` fed the raw value 100 and expected `MIN + 100`, which wraps once the range has only 51 values; it now uses `MID = RANGE / 2`. Red run: 2 failed (`test_gap_limits_match_fr32`, `test_tap_hold_matches_fr31`), 44 passed.
- [X] T067 [US2] Re-derive the fixed test times for a sequence of t … t + 100 (gap 75, hold 25) per FR-11, FR-30–FR-36, NFR-08, D18 (contradicts), keeping each test's intent. The tests do not compile until T068, because `GAP` is checked against the `cfg::` range.
  - `test/test_keypad_core/harness.h`: `GAP = 75` (was 200); keep its `static_assert`. `HOLD` stays `cfg::TAP_HOLD_MS`.
  - `test/test_keypad_core/test_double_tap.cpp`: comment "gap GAP (75 ms)". In `test_press_during_sequence_ignored_and_after_starts_new` the second press must be confirmed inside (t, t + 100): e.g. release the first press at raw 130 (confirmed 155) and press again at raw t + 65 − DEB (confirmed t + 65); keep the later press after the sequence (t + 400); the second sequence's gap becomes `cfg::DOUBLE_GAP_MAX_MS` instead of the literal 250, in both `rawForGap(...)` and `expectSequence(..., t + 400, ...)`. In `test_other_key_independent`, key 2's raw release at t + GAP − DEB (175) would land on the tick its press is confirmed: press key 2 at raw 130 instead (confirmed 155, still during key 1's sequence) and expect its key-down at 155; its key-up stays at t + GAP. In `test_switch_change_during_sequence_applies_next_press` switch 1 goes OFF at raw t + 50 − DEB (confirmed t + 50, inside the sequence); update the comment. Check every other literal against the new sequence and keep `test_gap_extremes` on the `cfg::` limits. Done 2026-12-04 with the suggested values; the other literals were checked and still fall where their tests intend.
  - `test/test_keypad_core/test_link_loss.cpp`: `startSequence` comment "gap GAP = 75 … tap 1 down 125, up 150; tap 2 down 200, up 225"; `test_loss_during_gap` at 175 (was 250, now after the sequence); `test_loss_during_tap1` at 140 and `test_loss_during_tap2` at 125 + GAP + 15 = 215 already fall in [125, 150) and [200, 225).
- [X] T068 [US2] In `include/config.h` set `TAP_HOLD_MS = 25` (comment `FR-31, D18`), `DOUBLE_GAP_MIN_MS = 50` and `DOUBLE_GAP_MAX_MS = 100` (comments `FR-32, D18 key-down to key-down, inclusive`) per FR-31, FR-32, D18 (contradicts) and contracts/config.md. The `static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS)` must still pass (25 < 50). T066 and T067 must pass with `pio test -e native`. Done 2026-12-04: 46 of 46 tests pass.
- [X] T069 [P] [US5] Update `tools/keytest.html` per NFR-02, FR-61, D18, KL1 and contracts/keytest-tool.md: `GAP_MIN = 35, GAP_MAX = 115` with the comment "host window for the 50-100 ms gap (AT-06, NFR-02, D18)"; `HOLD_TARGET = 25` (`HOLD_TOL` stays 15) with the comment "tap hold 25 +/- 15 ms (FR-31, D18)"; the lead text "[35, 115] ms, holds within 25 ± 15 ms", plus one sentence that on Windows these hints are not meaningful after an idle pause (KL1).
- [X] T070 [P] [US2] Update `README.md` per FR-31, FR-32, NFR-02, D18, KL1: the overview (line 5, "random 50–100 ms pause"), the double-tap description (hold 25 ms; gap "from 50 to 100"), the host window in the testing section (35–115 ms), the configuration table (`TAP_HOLD_MS` 25; `DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS` 50, 100), and the Windows limitation paragraph: with the 50–100 ms gap the late first report arrives at about the same time as tap 2, so the host timing is not meaningful on Windows; Linux is the primary host for now (known limitation KL1).
- [X] T071 [P] Update `specs/001-ble-two-key-keypad/acceptance-results.md` per D18: mark AT-06, AT-08 and AT-15 OPEN on both OSes ("re-run, D18"), keep the earlier evidence as "Earlier result, against [100, 250] / hold 40", point AT-15 to T075 instead of T064, and add a note that on Windows the host-side timing of AT-06 and AT-15 is excepted (KL1) while the character counts and device log stay binding.
- [X] T072 Run the merge gates per Constitution workflow gate 4 (partial): `pio run -e esp32dev` with zero warnings in project code, `pio test -e native` all green, `tools/check.sh`. Confirm `FR-31`, `FR-32` and `D18` appear in the `config.h` comments, and that no `[100, 250]`, `100–250`, `[85, 265]` or 40 ms hold remains in `include/`, `lib/`, `test/`, `tools/` or `README.md` outside historical notes. Done 2026-12-04: build SUCCESS with 0 warnings, 46/46 tests, all static checks pass, no stale values found.
- [ ] T073 [US2] MANUAL: flash the T068 build and run AT-06 per AT-06, SC-003, NFR-02, D15, D18. **Linux** (full): 50 presses ≥ 1 s apart; binding: every device-log gap in [50, 100] ms and every hold 25 ± 5 ms; host guidance: intervals in [35, 115], min < 65, max > 85, σ > 10, holds 25 ± 15 ms. **Windows 11** (KL1): exactly 100 × `1` and the binding device-log checks only. Replace the AT-06 row in `acceptance-results.md` and save the logs under `logs/` (e.g. `at06-linux-d18.log`, `at06-windows-d18.log`).
- [ ] T074 [US2] MANUAL: run AT-08 on Linux and on Windows 11 per AT-08, FR-34, D18 (KL1 does not affect it: it checks the character count and the device log): press `BTN_1` twice quickly until the serial log shows the second press confirmed while the sequence is running (before tap 2's key-up, 75–125 ms after the first confirmed press); that pair gives exactly `11`. Record the log excerpt in the AT-08 row of `acceptance-results.md`.
- [ ] T075 [US3] MANUAL: run AT-15 per AT-15, SC-004, NFR-04, D18 (supersedes T064): 10 presses each after ≥ 30 s idle. **Linux**: exactly `11` each, host intervals in [35, 115] ms, device gaps in [50, 100] ms, no `CONN` line during idle, latency 0. **Windows 11**: the same except the host intervals (KL1). Update the AT-15 row in `acceptance-results.md` and save the logs under `logs/`.

---

## Phase 11: Convergence D19

**Purpose**: Apply requirements v1.8 decision D19: new FR-37, at least `DOUBLE_REPEAT_GAP_MS`
= 50 ms key-up between two double taps of the same button (tap 2 key-up → next tap 1
key-down); an earlier press is deferred, not dropped. FR-34 and FR-36 cover the deferred
state; NFR-01 exception for a deferred tap 1; new AT-22. Design: plan.md "Amendment D19:
design impact", data-model §2, research R13.

**Order**: T076 (tests; they do not compile until T077), T077 (plumbing; the new tests compile
and fail), T078 (state machine; all tests pass). T079 and T080 can run in parallel at any
time. T081 after T076–T080. MANUAL T082 after T081, on the T078 build.

- [X] T076 [US2] Write the FR-37 tests first per FR-11, FR-33–FR-37, NFR-08, D19, Constitution II:
  - `test/test_keypad_core/harness.h`: set `t.repeatGap = cfg::DOUBLE_REPEAT_GAP_MS` in `defaultTiming()`, and add `constexpr Ms REPEAT = cfg::DOUBLE_REPEAT_GAP_MS;`.
  - `test/test_keypad_core/test_double_tap.cpp`, new tests registered in `run_double_tap_tests()` (default sequence t … t + 100, so tap 2's key-up is at E = t + GAP + HOLD): (1) `test_repeat_gap_matches_fr37`: `cfg::DOUBLE_REPEAT_GAP_MS == 50`; (2) `test_press_on_tap2_up_tick_is_deferred`: the next press confirmed on tick E gives its tap 1 key-down at exactly E + REPEAT and a full sequence from there; (3) `test_press_inside_repeat_gap_is_deferred`: confirmed at E + 20 → tap 1 at E + REPEAT; (4) `test_press_after_repeat_gap_starts_at_once`: confirmed at E + REPEAT + 10 → tap 1 on that tick; (5) `test_presses_during_deferral_ignored`: two more press/release pairs while deferred → exactly 8 calls in total (two sequences); (6) `test_release_during_deferral_still_sends_two_taps` (FR-33); (7) `test_switch_off_during_deferral_keeps_double` (FR-35: the deferred sequence is `Mode::Double`, and no single-mode key-down follows); (8) `test_other_key_not_deferred` (FR-11: key 2 in double mode, pressed within key 1's repeat gap, starts at once); (9) `test_single_mode_not_deferred` (switch 1 OFF after a double tap, a single press within 50 ms of E is sent at once); (10) `test_press_after_wait_release_still_deferred`: button held past E (WaitRelease), released and pressed again so the press is confirmed before E + REPEAT → tap 1 at E + REPEAT.
  - `test/test_keypad_core/test_link_loss.cpp`: `test_loss_during_deferral`: link lost while deferred → exactly one `releaseAll` and no further key-down for that press; the button must be released and pressed again (FR-36, FR-37). Done 2026-12-04: 11 new tests (10 double-tap, 1 link loss). The "presses during deferral" test uses a 5 ms debounce, because with 25 ms a release and a new press take ≥ 50 ms and cannot land inside the deferral.
- [X] T077 [US2] Plumbing per FR-37, NFR-07, contracts/config.md and contracts/core-interfaces.md: in `include/config.h` add `constexpr uint32_t DOUBLE_REPEAT_GAP_MS = 50;  // FR-37, D19 tap 2 key-up to next tap 1 key-down` after `DOUBLE_GAP_MAX_MS`; in `lib/keypad_core/keypad.h` add `repeatGap` to `kp::Timing` after `gapMax` (comment FR-37); pass it to both `KeyChannel`s in `lib/keypad_core/keypad.cpp` (new constructor parameter `Ms repeatGap`, stored, not yet used); add `cfg::DOUBLE_REPEAT_GAP_MS,  // FR-37` to the `kp::Timing` initializer in `src/main.cpp` in the same position. After this task the T076 tests compile and the deferral tests fail. Done 2026-12-04: the field was marked `[[maybe_unused]]` for the red run (`-Werror` rejects an unused private field), removed in T078. Red run: 7 deferral tests failed (e.g. "Expected 275 Was 225": tap 1 on the tick of the previous tap 2 key-up, the reported bug), 50 passed.
- [X] T078 [US2] Implement the `Deferred` state in `lib/keypad_core/key_channel.h` and `key_channel.cpp` per data-model §2, FR-34–FR-37, D19: fields `lastUp_` and `hasLastUp_`; the `Tap2Down` exit sets them; a double-mode press in `Idle` with `hasLastUp_ && now − lastUp_ < repeatGap_` goes to `Deferred` and emits nothing; `poll()` in `Deferred` starts the sequence (factor the existing start code into one private `startSequence(now)`: `keyDown`, `t0_ = now`, `gapMs_ = draw()`, `Tap1Down`) on the first tick with `now − lastUp_ ≥ repeatGap_`; `inSequence()` includes `Deferred`; `cancel()` handles it like the other sequence states; in `Idle`, `WaitRelease` and `SingleHeld`, `poll()` clears `hasLastUp_` once the gap has passed (wrap safety). Comments carry FR-37 and D19. All tests pass with `pio test -e native`. Done 2026-12-04: 57 of 57 tests pass.
- [X] T079 [P] [US2] Update `README.md` per FR-37, D19: in the double-tap description add that two double taps of the same button are at least 50 ms apart (an early press waits, it is not lost) and why (some programs merge a release and press that arrive together); add `DOUBLE_REPEAT_GAP_MS` | 50 to the configuration table.
- [X] T080 [P] Update `specs/001-ble-two-key-keypad/acceptance-results.md` per D19: add an AT-22 row (FR-37, FR-34, FR-30; Windows "—", Linux OPEN, "re-run in T082"), add T082 to the task list in the header, and add a D19 note under the D18 note.
- [X] T081 Run the merge gates per Constitution workflow gate 4 (partial): `pio run -e esp32dev` with zero warnings in project code, `pio test -e native` all green, `tools/check.sh` (it checks that FR-37 is referenced in code). Record the results in acceptance-results.md "Other checks". Done 2026-12-04: build SUCCESS with 0 warnings, 57/57 tests, all static checks pass.
- [ ] T082 [US2] MANUAL: flash the T078 build and run AT-22 on Linux per AT-22, FR-37, SC-011, D19 while capturing the serial log: press `BTN_1` as fast as possible for 20 s with switch 1 ON; count the characters. Pass: characters even and = 2 × sequences in the log; every tap 2 key-up → next tap 1 key-down of key 1 ≥ 50 ms; every gap in [50, 100] and every hold 25 ± 5 ms. Save the log under `logs/` (e.g. `at22-linux-d19.log`) and fill the AT-22 row. If the host count is odd while the log is even, record it and follow research R13 "Remaining risk".

---

## Phase 12: Convergence D20

**Purpose**: Apply requirements v1.9 decision D20: FR-32 gap narrowed from [50, 100] to
[75, 100] ms (tap hold 25 ms unchanged), so the key is up for at least 50 ms between the two
taps; NFR-02 host window [60, 115] ms; AT-06 guidance min < 85, max > 90, σ > 5 ms (binding:
gaps in [75, 100], holds 25 ± 5 ms); AT-08 sequence length 100–125 ms; AT-15 interval
[60, 115]. Evidence: `logs/d20-linux-btn2-lost-tap.log`, research R8 "D20". Design: plan.md
"Amendment D20: design impact". The MANUAL tasks T073–T075 and T082 run on the T084 build
instead of the D18/D19 builds.

**Order**: T083 (test fails), T084 (passes). T085–T087 in parallel at any time. T088 after
T083–T087. MANUAL T089 after T088.

- [X] T083 [US2] Update `test/test_keypad_core/test_gap_source.cpp` per FR-32, D20, Constitution II (contradicts): `test_gap_limits_match_fr32` asserts `cfg::DOUBLE_GAP_MIN_MS == 75` and `cfg::DOUBLE_GAP_MAX_MS == 100`; the `RANGE` comment becomes `// 26 for [75, 100] (D20)`, the limits-test comment `// FR-32, D20: the configured limits are [75, 100] ms.`, the header `(D18)` → `(D20)` for FR-32, and the χ² example "~52.7 for 25 dof". Fails until T084. Done 2026-12-04: red run 1 failed (`Expected 75 Was 50`), 56 passed.
- [X] T084 [US2] In `include/config.h` set `DOUBLE_GAP_MIN_MS = 75` with the comment `FR-32, D20 key-down to key-down, inclusive` per FR-32, D20 and contracts/config.md; update the comment of the shared test gap in `test/test_keypad_core/harness.h` (`GAP = 75` is now the range minimum, D20). `static_assert(TAP_HOLD_MS < DOUBLE_GAP_MIN_MS)` holds. All tests pass with `pio test -e native`. Done 2026-12-04: 57 of 57 tests pass.
- [X] T085 [P] [US5] Update `tools/keytest.html` per NFR-02, FR-61, D20 and contracts/keytest-tool.md: `GAP_MIN = 60, GAP_MAX = 115` with the comment "host window for the 75-100 ms gap (AT-06, NFR-02, D20)", and the lead text "[60, 115] ms".
- [X] T086 [P] [US2] Update `README.md` per FR-32, NFR-02, D20: the overview ("random 75–100 ms pause"), the double-tap description (gap "from 75 to 100", key up for at least 50 ms between the taps), the host range (60–115 ms), the configuration table (`DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS` 75, 100), and the Windows limitation paragraph ("With the 75–100 ms gap").
- [X] T087 [P] Update `specs/001-ble-two-key-keypad/acceptance-results.md` per D20: add a D20 note under the D19 note (gap [75, 100]; AT-06, AT-08, AT-15 and AT-22 results recorded before D20 do not count; the evidence log), mark AT-06, AT-08 and AT-15 "re-run, D20" and point them and AT-22 to the T084 build.
- [X] T088 Run the merge gates per Constitution workflow gate 4 (partial): `pio run -e esp32dev` with zero warnings in project code, `pio test -e native` all green, `tools/check.sh`; confirm no `[50, 100]`, `50–100`, `[35, 115]` or `35–115` remains in `include/`, `lib/`, `test/`, `tools/` or `README.md` outside historical notes. Record the results in acceptance-results.md "Other checks". Done 2026-12-04: build SUCCESS with 0 warnings, 57/57 tests, all static checks pass, no stale values.
- [ ] T089 [US2] MANUAL: flash the T084 build and repeat the D20 experiment on Linux per FR-32, NFR-02, D20 while capturing the serial log: press `BTN_2` (switch 2 ON) at a normal pace, about 1 s apart, for at least 5 minutes, and note any double tap that gives one character. Pass: no lost tap; every logged gap in [75, 100] ms and every hold 25 ± 5 ms. Save the log under `logs/` (e.g. `d20-linux-btn2-check.log`). Then continue with T073–T075 and T082 on this build. **Result 2026-12-04: FAIL.** A tap was lost again on Linux in a complete, on-time sequence with a 70 ms key-up ([log](logs/d20-linux-btn2-check.log), 105 sequences, all complete), so D20 did not fix it. Kept open; investigation paused in [OI-001](../../open-issues/OI-001-lost-tap-in-double-tap-on-linux.md).

---

## Phase 13: Convergence D21

**Purpose**: Apply requirements v1.10 decision D21 and constitution v1.1.0 (Principle V):
single mode works like a pedal. A confirmed press sends one tap (key-down, `TAP_HOLD_MS` =
25 ms, key-up) at once; holding or releasing the button changes nothing (a 10 s hold gives one
press/release). New FR-22: a single tap is a sequence of one tap, so FR-34, FR-36 and FR-37
(≥ 50 ms key-up between two sequences of the same button, in any combination of modes; early
press deferred, not dropped) apply to it. FR-21 rewritten: the mode is fixed at the press
edge. AT-05, AT-09, AT-10, AT-13 reworded, new AT-23. Design: plan.md "Amendment D21: design
impact", data-model §2, research R14. OI-001 is left as is (user decision).

**Order**: T090, T091, T092 in parallel (tests; they compile against the current code and
the new cases fail), then T093 (state machine; all tests pass). T094–T097 in parallel at any
time. T098 after T090–T097. MANUAL T099–T102 after T098, on the T093 build.

Times below use the harness defaults `DEB = 25`, `HOLD = 25`, `REPEAT = 50`, `GAP = 75`
(`test/test_keypad_core/harness.h`); "raw X → confirmed Y" means the input changes at tick X
and the debounce confirms it at Y. A single tap is `Down(K, Single, t)`, `Up(K, Single, t + HOLD)`.

- [X] T090 [P] [US1] Rewrite `test/test_keypad_core/test_single_mode.cpp` (and one test in `test_boot_gesture.cpp`) for FR-20, FR-22, FR-37, FR-11, FR-08, NFR-01, D21, constitution V (write first; update the file header comment to list FR-20–FR-22, FR-37, D21). Switches OFF unless noted:
  - replace `test_press_and_release_emit_down_and_up` with `test_press_sends_one_tap`: raw press 100; no call before tick 125; `Down(K1, Single, 125)` on tick 125 (NFR-01) and `Up(K1, Single, 150)`; raw release 200, run to 400 → still exactly 2 calls (nothing at the release);
  - replace `test_long_hold_gives_no_repeats` with `test_ten_second_hold_gives_one_tap`: K2 raw press 100, held to 10100 → exactly `Down(K2, Single, 125)`, `Up(K2, Single, 150)` (constitution V);
  - new `test_early_release_changes_nothing`: `Timing` with `debounce = 5`; raw press 100 → confirmed 105; raw release 106 → confirmed 111, inside the tap → exactly `Down 105`, `Up 130`;
  - replace `test_two_keys_overlap` with `test_two_keys_tap_independently` (FR-11): K1 raw 100, K2 raw 110 → in order `Down K1 125`, `Down K2 135`, `Up K1 150`, `Up K2 160`;
  - `test_button_held_at_boot_is_ignored_until_released` (FR-08): expect 2 calls, `Down 1525` and `Up 1550`;
  - new `test_single_after_single_is_deferred` (FR-22, FR-37): raw press 100 (tap 125/150), raw release 126 → 151, raw press 152 → confirmed 177 (27 ms after the key-up) → second tap `Down 200`, `Up 225` (= 150 + REPEAT); exactly 4 calls;
  - new `test_single_after_repeat_gap_starts_at_once`: as above but the second press confirmed at 210 → `Down 210`, `Up 235`;
  - new `test_press_during_single_tap_ignored` (FR-22, FR-34): `debounce = 5`; raw press 100 → 105 (tap 105–130); raw release 107 → 112; raw press 113 → 118 (inside the tap, ignored); raw release 119 → 124; run to 1000 → exactly 2 calls; raw press 1000 → `Down 1005`, `Up 1030`;
  - new `test_release_during_deferred_single_tap` (FR-20, FR-37): `debounce = 5`; raw press 100 → 105, tap up 130; raw release 106 → 111; raw press 140 → 145, deferred to 180; raw release 150 → 155, inside the deferral → second tap `Down 180`, `Up 205`;
  - keep `test_bouncy_presses_counted_exactly` (FR-51, FR-52: 100 downs and 100 ups) and `test_presses_emitted_while_waiting` (FR-06: 1 down and 1 up) unchanged;
  - register every test in `run_single_mode_tests()`;
  - also in `test/test_keypad_core/test_boot_gesture.cpp` (FR-08, FR-20): `test_no_key_events_until_pressed_again` now expects 2 key calls after the new press of button 2 (raw 6000), `Down(K2, Single, 6025)` and `Up(K2, Single, 6050)`, instead of 1 call ending in `Down`.
- [X] T091 [P] [US2] Update `test/test_keypad_core/test_double_tap.cpp` for FR-11, FR-21, FR-22, FR-35, FR-37, D21 (file header: add FR-22, D21):
  - `test_other_key_independent`: key 2 (single) gives `Down(K2, Single, 155)`, `Up(K2, Single, 180)`, whatever its release;
  - `test_switch_change_during_sequence_applies_next_press`: the final press gives 6 calls in total, `calls[4] = Down(K1, Single, 2125)` and `calls[5] = Up(K1, Single, 2150)`;
  - replace `test_switch_on_while_single_held` with `test_switch_on_during_single_tap_finishes` (FR-21): switches OFF, one gap queued; raw press 100 (`Down Single 125`); switch 1 raw ON 110 → confirmed 135, inside the tap → `Up(K1, Single, 150)`; button held to 1000 → exactly 2 calls; raw release 1000, raw press 1100 → `expectSequence(calls, 2, K1, 1125, GAP)`, 6 calls;
  - new `test_switch_on_during_deferred_single_tap_keeps_single` (FR-21, FR-37): switches OFF; raw press 100 (tap 125/150); raw release 126 → 151; raw press 152 → 177 (deferred to 200); switch 1 raw ON 160 → 185, inside the deferral → `Down(K1, Single, 200)`, `Up(K1, Single, 225)`; button held to 1000 → exactly 4 calls, no double tap;
  - new `test_switch_on_while_held_after_single_tap` (FR-21, mirrors AT-10): raw press 100 (tap 125/150); switch 1 raw ON 200 → 225 while held; held to 2000 → exactly 2 calls; raw release 2000, raw press 2100 → double sequence at 2125;
  - `test_mode_sampled_at_confirmed_press_edge`, second block (switch confirmed 1 ms after the press edge): expect `Down(K1, Single, 125)` and `Up(K1, Single, 150)` (was 126);
  - replace `test_single_mode_not_deferred` with `test_single_after_double_is_deferred` (FR-22, FR-37): `e = firstSequence(h)` (= 225); switch 1 raw OFF 130 → 155; `pressConfirmedAt(h, e + 10)` → single tap `Down(K1, Single, e + REPEAT)`, `Up(K1, Single, e + REPEAT + HOLD)`; 6 calls;
  - new `test_double_after_single_is_deferred` (FR-22, FR-37): switches OFF, one gap queued; raw press 100 (tap 125/150); raw release 126 → 151; switch 1 raw ON 130 → 155; raw press 152 → 177 → `expectSequence(calls, 2, K1, 200, GAP)`;
  - register the new tests in `run_double_tap_tests()` and remove the replaced ones.
- [X] T092 [P] [US3] Update `test/test_keypad_core/test_link_loss.cpp` for FR-07, FR-22, FR-36, D21:
  - `test_loss_with_single_key_held`: before the loss the calls are `Down Single 125`, `Up Single 150`; link lost at 500 → `calls[2]` is `ReleaseAll` at 500; link back, still held to 2000 → 3 calls; release → nothing; raw press 2100 → `Down(K1, Single, 2125)`, `Up(K1, Single, 2150)`;
  - new `test_loss_during_single_tap`: switches OFF; raw press 100 (`Down 125`); link lost at 140 → `ReleaseAll` at 140 and **no** `Up` at 150; exactly 2 calls to 1000; link back, still held to 1500 → nothing; raw release 1500, raw press 1600 → `Down(K1, Single, 1625)`;
  - new `test_loss_during_deferred_single_tap`: switches OFF; raw press 100 (tap 125/150), raw release 126 → 151, raw press 152 → 177 (deferred to 200); link lost at 190 → exactly `Down 125`, `Up 150`, `ReleaseAll 190` to 1000, no key-down at 200; link back; raw release 1500, raw press 1600 → `Down(K1, Single, 1625)`;
  - register the new tests in `run_link_loss_tests()`.
  After T090–T092, run `pio test -e native` and record the red run in this task line (expected failures: every test that expects the single-mode `Up` `HOLD` after the press, the deferral tests and the link-loss tests). Done 2026-12-05. Red run after T090–T092: 21 of 67 failed (all D21 cases, e.g. `test_press_sends_one_tap` "Expected 150 Was 225": the old code sent the key-up at the release), 46 passed. `test_switch_on_while_held_after_single_tap` first passed on the old code because it checked only the call count; it now also asserts the key-up at 150 and failed red.
- [X] T093 [US1] Implement the single tap in `lib/keypad_core/key_channel.h`, `key_channel.cpp` and `keypad.cpp` per data-model §2, plan "Amendment D21", FR-20–FR-22, FR-34–FR-37, D21:
  - `key_channel.h`: remove `SingleHeld` from `State` (`Idle, Deferred, Tap1Down, Gap, Tap2Down, WaitRelease`); remove `onSwitchOn()`; add `Mode seqMode_ = Mode::Single;  // FR-21, FR-35: mode of the current press, fixed at its press edge`; add `void endSequence(Ms now);`; header comment `FR-20..FR-22, FR-30..FR-37, D21`; `lastUp_` comment "last key-up of the previous sequence, single or double (FR-37, D21)";
  - `step()` in `Idle` on `Pressed`, either mode: `seqMode_ = mode`; if `hasLastUp_ && now − lastUp_ < repeatGap_` → `Deferred` (FR-37, FR-22), else `startSequence(now)`; remove the `SingleHeld` case;
  - `startSequence(now)`: `sink_.keyDown(key_, seqMode_)`, `t0_ = now`, `gapMs_ = gap_.draw()` **only if** `seqMode_ == Mode::Double` (a single tap consumes no random number), `state_ = Tap1Down`;
  - `poll()` `Tap1Down`: on `elapsed >= tapHold_` emit `sink_.keyUp(key_, seqMode_)`; if `seqMode_ == Mode::Single` call `endSequence(now)` (FR-20), else go to `Gap`; `Gap` and `Tap2Down` emit with `Mode::Double` as now, and `Tap2Down` calls `endSequence(now)`;
  - `endSequence(now)`: `lastUp_ = now; hasLastUp_ = true; state_ = buttonDown_ ? WaitRelease : Idle;` (FR-33, FR-37);
  - `keypad.cpp`: remove `if (sw_[n].stable()) ch_[n].onSwitchOn();` and keep the `switchChanged` log call; comment `FR-21, D21: a switch change never affects a channel; the mode is read at the press edge`;
  - `inSequence()`, `cancel()`, `onBoot()` and the wrap-safety branch of `poll()` stay as they are.
  All tests pass with `pio test -e native`; `pio run -e esp32dev` builds with no warnings (`-Werror`). Done 2026-12-05: 67 of 67 tests pass; `pio run -e esp32dev` SUCCESS with 0 warnings.
- [X] T094 [P] Update the comments in `include/config.h` per NFR-07, FR-20, FR-37, D21 and contracts/config.md (values unchanged): `TAP_HOLD_MS` → `// FR-31, FR-20, D18, D21: hold of every tap, single and double`; `DOUBLE_REPEAT_GAP_MS` → `// FR-37, D19, D21 last key-up of a sequence to next first key-down, both modes`. Check that the comment above `ble_hid_sink.cpp`'s `TapCounter` ("Single-mode events are always tap 1") is still true; no code change in `src/`. Done 2026-12-05: the `TapCounter` comment is still true; no `src/` change.
- [X] T095 [P] [US5] Update the lead text of `tools/keytest.html` per FR-61, FR-20, D21 and contracts/keytest-tool.md: add one sentence that in single mode every press gives one key-down and one key-up with a hold of 25 ± 15 ms, and no autorepeat however long the button is held. No logic change.
- [X] T096 [P] [US1] Update `README.md` per FR-20–FR-22, FR-37, D21: the overview (switch OFF = single mode, one tap per press); the **Single mode** bullet (one 25 ms tap at the press, like a pedal; holding or releasing changes nothing; no autorepeat, a 10 s hold gives one `1`; two taps of the same button are at least 50 ms apart, an early press waits); the "Two keys" bullet (no longer "hold one while the other runs a double tap"; both keys work at the same time); the double-tap paragraph about the 50 ms (now "two sequences of the same button, single or double"); the configuration table (`TAP_HOLD_MS`: "How long each tap holds the key, in both modes"; `DOUBLE_REPEAT_GAP_MS`: "Minimum time the key stays up between two taps or double taps of the same button"); any acceptance or testing text that mentions autorepeat in single mode.
- [X] T097 [P] Update `specs/001-ble-two-key-keypad/acceptance-results.md` per D21: add T099–T102 (D21) to the task list in the header; add a D21 note under the D20 note (single mode sends one tap per press; AT-04, AT-05, AT-09, AT-10, AT-13 and AT-14 results recorded before D21 do not count; new AT-23); mark AT-04, AT-05, AT-09, AT-10, AT-13 and AT-14 "OPEN (re-run, D21)" on both OSes, keeping the earlier evidence as "Earlier result, before D21 (single mode mirrored the button)"; update their "Covers" cells to match requirements §5 (AT-05: FR-20, FR-31; the others unchanged); add an AT-23 row (FR-20, FR-22, FR-37; Windows "—", Linux OPEN, "new in D21, run in T102").
- [X] T098 Run the merge gates per Constitution workflow gate 4 (partial): `pio run -e esp32dev` with zero warnings in project code, `pio test -e native` all green, `tools/check.sh` (it checks that every FR in spec.md, now including FR-22, is referenced in code, tests or tools). Confirm that no `SingleHeld` or `onSwitchOn` remains in `lib/`, `test/` or `src/`, and that no text in `include/`, `lib/`, `test/`, `tools/` or `README.md` still says single mode mirrors the button or uses host autorepeat (outside historical notes). Record the results in acceptance-results.md "Other checks". `pio` is `~/.platformio/penv/bin/pio` on the dev Mac if it is not on `PATH`. Done 2026-12-05: build SUCCESS with 0 warnings, 67/67 tests, all static checks pass (FR-22 referenced), no `SingleHeld`/`onSwitchOn` and no stale single-mode wording.
- [ ] T099 [US1] MANUAL: flash the T093 build and run AT-04, AT-05 and AT-14 per requirements §5, FR-20, FR-31, FR-51, FR-52, SC-002, D21 while capturing the serial log. **Linux** (full) and **Windows 11** (character counts and device log). AT-04: exactly 20 × `1` and 20 × `2`, every logged hold 25 ± 5 ms. AT-05: five 2 s holds → exactly 5 × `1`, no autorepeat; each press logs one `KEY 1 down mode=single` at the confirmed press and one `KEY 1 up mode=single` 25 ± 5 ms later, nothing at the release. AT-14: 100 quick taps → exactly 100 × `1`. Fill the rows in `acceptance-results.md` and save the logs under `logs/` (e.g. `at04-05-14-linux-d21.log`).
- [ ] T100 [US2] MANUAL: run AT-09 and AT-10 per requirements §5, FR-11, FR-21, FR-41, D21 on Linux and Windows 11 while capturing the serial log. AT-09: switch 2 OFF, switch 1 ON, both buttons pressed at about the same time, 10 rounds → exactly 20 × `1` and 10 × `2`, and in at least one round the log shows key 2's tap inside key 1's double tap. AT-10: switch 1 OFF, hold `BTN_1`, turn switch 1 ON, hold 2 s, release, press once more → exactly `111`, and `LED_DOUBLE_1` turns on with the switch. Fill both rows.
- [ ] T101 [US3] MANUAL: run AT-13 per requirements §5, FR-07, FR-36, D21 on Linux and Windows 11: switch 1 OFF, hold `BTN_1` (one `1`), host Bluetooth off, release, Bluetooth on, wait for the reconnect, then press `BTN_1` and `BTN_2` → one `1` before the reconnect and nothing else, no stuck key, normal typing after it; the log shows `KEY release_all reason=link_lost`. Fill the AT-13 row.
- [ ] T102 [US1] MANUAL: run AT-23 on Linux per requirements §5, FR-20, FR-22, FR-37, SC-012, D21 while capturing the serial log: switch 1 OFF, press `BTN_1` as fast as possible for 20 s, count the characters. Pass: characters = number of single taps in the log; every hold 25 ± 5 ms; every `KEY 1 down` ≥ 50 ms (−0/+5) after the previous `KEY 1 up`. Save the log under `logs/` (e.g. `at23-linux-d21.log`) and fill the AT-23 row. If the host count is lower than the log count, record it in OI-001 (hypothesis H1, short hold) rather than changing the firmware.
