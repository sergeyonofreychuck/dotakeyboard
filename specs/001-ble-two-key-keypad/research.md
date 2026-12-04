# Phase 0 Research: BLE Two-Key Keypad

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-02

Sources: source code of HijelHID_BLEKeyboard tag `0.6.0` and NimBLE-Arduino tag `2.5.2`
(cloned and read), and the pioarduino 55.03.39 platform installed on the development Mac
(`~/.platformio`). Line references are to those upstream files.

---

## R1. HID library: HijelHID_BLEKeyboard, vendored fork with five patches

**Decision**: Use HijelHID_BLEKeyboard **0.6.0** (tag `0.6.0`, commit
`920dab58a458165cfcec21ce9dbb3f43ee0a2f1c`, 2026-11-04), **vendored** in
`lib/HijelHID_BLEKeyboard/` with the upstream commit recorded in `UPSTREAM.md` and every change
kept as a reviewable patch in `lib/HijelHID_BLEKeyboard/patches/`. The patches are P1–P5 below.
Each one exists because the unmodified library breaks a MUST.

| Patch | Upstream behaviour (file:line in 0.6.0) | Violates | Change |
|---|---|---|---|
| **P1 No idle power saving** | `_idleCalloutCb` (`.cpp:178`) asks for latency 4 and ≥ 15 ms after 5 s idle; `_transitionToActive()` then blocks 100 ms (`delay(HID_IDLE_WAKE_PAUSE_MS)`, `.cpp:915`) on the next key. | NFR-04, NFR-12, NFR-03, FR-09 | The idle callout is never created or armed; `_ConnState::Idle` is unreachable. |
| **P2 Event-driven fast-link policy** | `_checkActiveApplied()` (`.cpp:934`) runs on key events, falls back to **15 ms** and then to the "last good" interval if the host refuses 7.5 ms; `_firstKeyLinkCheck` blocks 100 ms (`.cpp:949`). | FR-09 ("MUST NOT request a longer interval"), NFR-03 | Remove the key-event check, both fallbacks and the blocking wake. Add `onConnParamsUpdate` to the library's server callbacks: if the link is slower than 7.5 ms / latency 0, re-request the policy values, at most `CONN_MAX_REREQUESTS` (3) times per connection. Request once after authentication, as upstream does. The values come from `include/config.h` through a new `setLinkPolicy()` API (6/0/300/3); the library's own constants are no longer used for requests. A different supervision timeout alone is logged, not re-requested. |
| **P3 Link-parameter observer** | No way for the sketch to see granted parameters; the library owns `NimBLEServerCallbacks`. | FR-60, FR-09 ("the firmware logs them") | Public `setConnParamsCallback(fn(interval, latency, timeout, retry))`, called from the NimBLE host task at connect, after authentication and on every update. |
| **P4 Non-blocking Windows priming** | `_sendKeyReport()` (`.cpp:1594–1615`): if no report for `HID_WINDOWS_PRIME_MS` = 800 ms, it sends an **all-zero** report, then `delay(50)`, then the real report. | NFR-01 (5 ms), NFR-02 (tap 1 is 50 ms late, so every host interval shrinks by 50 ms and AT-06 fails), FR-11 (the zero report briefly releases a key that is held) | Remove the blocking prime. Add a public `wakeLink()` that re-sends the **current, unchanged** report if no report went out for 800 ms (non-destructive, non-blocking). Whether the firmware calls it depends on spike step S5 (see R9). |
| **P6 Notify the connected host only** *(added in implementation, 2026-12-03)* | `_sendKeyReport()` calls `notify()` with no handle, so NimBLE runs `ble_gatts_chr_updated()`. Besides notifying, it writes `value_changed = 1` to the NVS CCCD record of every bonded host that is **not** connected, the first time after that host's last connection. | NFR-01: with two bonds, the first key-down after each connection took 4–9 ms inside the library call (Linux 3 of 94; Windows `W KEY 1 down late 9ms (library call 9110us)` on the first press after a reboot). | `notify(_connHandle)`: `ble_gattc_notify_custom()` to the authenticated host only; no store access. It also stops NimBLE from replaying a stale report to the other host when it reconnects. |
| **P5 Radio at maximum** | `setTxPower(8)` calls `NimBLEDevice::setPower(ESP_PWR_LVL_P9)` (`.cpp:819`). `setPower` takes **dBm**: the enum value 7 is read as 7 dBm and rounded to `ESP_PWR_LVL_P6`, so TX is **+6 dBm** while the log says +9. Advertising interval is 20–40 ms (`setMaxInterval(0x40)`, `.cpp:531`). Advertised preferred connection interval is 20–40 ms (`setPreferredParams(0x10, 0x20)`, `.cpp:528`). | FR-05, NFR-12 | New `setTxPowerLevel(level)` calls `NimBLEDevice::setPowerLevel()` for `ADV`, `SCAN` and `DEFAULT` (the default covers every connection handle that is not set on its own); upstream `setTxPower()` is fixed the same way. New `setAdvertisingInterval(min, max)`; preferred connection parameters use the `setLinkPolicy()` interval. The firmware passes `ESP_PWR_LVL_P9`, 32/48 units (20–30 ms) and 6 units (7.5 ms) from `include/config.h`; the library hard-codes none of them (Constitution VI). |

**Rationale**:
- requirements NFR-04 sets the order: a pinned fork first, NimBLE direct second. The fork is
  viable: P1–P5 are small and local, and the library already handles bonding, the HID
  descriptor, Just Works pairing and the Windows/Linux quirks, which are the risky parts.
- Vendoring, rather than a Git URL to a personal fork, keeps the patch reviewable in this
  repo, needs no extra GitHub repository, and is allowed by requirements §7.5. Pinning is
  satisfied by the recorded upstream commit (NFR-10).
- `isPaired()` (`.cpp:641`) returns `_authenticated`, which is the correct "ready to send"
  signal (FR-06). `press()` checks only `_connected` (`.cpp:1042`), so the firmware must apply
  its own `isPaired()` gate.
- `clearBonds()` (`.cpp:652`) works while running: it stops advertising, unpairs each peer
  through GAP (which also drops a live link) and restarts advertising. That is what FR-08
  needs after `begin()`.
- `tap()` and `print()` use `delay()` and are never called (NFR-03, requirements §7.3).
- Advertising never times out (T040, code reading, 2026-12-03): every call in the vendored
  library is `NimBLEDevice::startAdvertising()` with no argument (`begin()` first-time and
  restart paths, `clearBonds()`, `_onDisconnect()`), and NimBLE-Arduino 2.5.2 declares
  `startAdvertising(uint32_t duration = 0)`, where 0 means forever. `_onDisconnect()` restarts
  it whenever the stack is running, so a bonded host reconnects with no user action (FR-04,
  NFR-06, NFR-12).

**Switch criteria to fallback 1** (HID directly on NimBLE-Arduino `NimBLEHIDDevice`): the spike
fails to pair or type on Windows 11 or Linux; or any of P1–P5 cannot be made to work in about
50 changed lines; or a further hidden blocking path is found in the report path. The
fallback reuses the whole design. Only `src/ble_hid_sink.*` changes, because the core is
library-agnostic.

**Alternatives considered**:
- *Unpatched library + application workarounds*: rejected. The idle timer and the 15 ms
  fallback cannot be turned off from a sketch (compile-time `#define`s inside the `.cpp`), and
  sending fake reports is forbidden (NFR-04).
- *Fallback 1 straight away*: technically attractive (full control), but requirements order
  the fork first. It is kept as the documented plan B.
- *T-vK/ESP32-BLE-Keyboard (fallback 2)*: Bluedroid-based, unmaintained for Arduino-ESP32
  3.x. Last resort only.

## R2. NimBLE-Arduino version

**Decision**: `h2zero/NimBLE-Arduino@2.5.2` (tag `2.5.2`, commit `11876a729e29`,
2026-10-25), pinned exactly in `lib_deps`.

**Rationale**: requirements ask for 2.5.x, and HijelHID 0.6.0 declares support for
"NimBLE-Arduino 2.3.8 through 2.5.x" (`.h:49`). 2.5.2 is the newest 2.5 patch release. It
provides everything the design uses: `setPower`/`setPowerLevel`/`getPowerLevel`,
`NimBLEServer::updateConnParams`, `onConnParamsUpdate(NimBLEConnInfo&)` (fired on
`BLE_GAP_EVENT_CONN_UPDATE`), and `NimBLEConnInfo::getConnInterval/Latency/Timeout`.

**Alternatives considered**: 2.6.0 (newest). Rejected because it is outside the range the HID
library supports. Revisit together with a HijelHID upgrade.

## R3. Platform and framework

**Decision (revised 2026-12-03, spike S3)**: `platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.313/platform-espressif32.zip`
(Arduino-ESP32 3.3.13, ESP-IDF 5.5.6), `board = esp32dev`, `framework = arduino`,
`board_build.f_cpu = 240000000L`, `monitor_speed = 115200`, `upload_speed = 460800`, no
`upload_port`/`monitor_port`.

**Rationale**: the original pin 55.03.39 (Arduino-ESP32 3.3.9, ESP-IDF 5.5.4) cannot do the
`custom_sdkconfig` hybrid compile with the installed PlatformIO Core 6.2.0.post1: it pins
SCons 4.8.1, while the core needs 4.11.1, and the nested build deletes the running SCons
(see "Spike results" S3). 55.03.312-1 and 55.03.313 are the first releases that pin
SCons 4.11.1 and require Core ≥ 6.2.0. 55.03.313 (2026-11-17) is the newest release on the
Arduino 3.3 line, so it still meets HijelHID's "Arduino Core ≥ 3.3.7". 61.04.00 moves to
Arduino 4.0 / IDF 6.1, which HijelHID 0.6.0 does not claim to support, so it is not used.

**Resolved (2026-12-04)**: requirements §7.1 now pins 55.03.313 (decision D16, requirements
v1.5) and the Constitution "Toolchain" constraint was amended to v1.0.1 in the same change.

## R4. Bluetooth modem sleep

**Finding**: the precompiled ESP32 `sdkconfig` of Arduino-ESP32 3.3.9 (and 3.3.13, checked in
spike S3) has
`CONFIG_BTDM_CTRL_MODEM_SLEEP=y`, `CONFIG_BTDM_CTRL_MODEM_SLEEP_MODE_ORIG=y`,
`CONFIG_BTDM_CTRL_LPCLK_SEL_MAIN_XTAL=y`. **Modem sleep is ON by default.**
`CONFIG_BT_CTRL_MODEM_SLEEP` does not exist for the classic ESP32. It belongs to the
newer chips.

**Decision**:
1. Primary, as requirements require: in `[env:esp32dev]`
   ```ini
   custom_sdkconfig =
       CONFIG_BTDM_CTRL_MODEM_SLEEP=n
   ```
   (Revised in spike S3: the form `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set` cannot be used
   in `platformio.ini`, because the ini parser drops it as a comment and the option ends up
   empty. Kconfig reads `=n` as "not set", and the generated sdkconfig then contains
   `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set`.)
   pioarduino then rebuilds the Arduino libraries with this setting ("hybrid compile"). The
   first build is slow and needs network access. Later builds are cached.
2. Runtime belt-and-braces: after `begin()`, call `esp_bt_sleep_disable()` (`esp_bt.h:582`,
   valid after `esp_bt_controller_enable()`) and log its result. With modem sleep compiled out
   it returns `ESP_ERR_NOT_SUPPORTED`, which is the expected success signal. `ESP_OK` means
   modem sleep was compiled in and has now been disabled at runtime.
3. Spike step S3 checks that the generated sdkconfig contains
   `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set` and records the runtime result. `src/radio.cpp`
   carries an `#error` if `CONFIG_BTDM_CTRL_MODEM_SLEEP` is set, so the setting cannot be lost
   silently. If the hybrid compile fails on macOS, first try to fix the build (retry with
   network access, clean `.pio/`, or build on Linux). If that fails too, work stops: step 2 alone does not meet
   Constitution IV ("disabled and verified in `sdkconfig`"), so using it needs an explicit
   decision and a constitution amendment (with a requirements §8.1 decision entry, because
   Principle IV is non-negotiable).

## R5. CPU frequency and power management

**Finding**: precompiled `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ=160`. Arduino applies the board
`f_cpu` at start-up. `CONFIG_PM_ENABLE` is **not set**, so dynamic frequency scaling and
automatic light sleep cannot run.

**Decision**: `board_build.f_cpu = 240000000L`, plus `setCpuFrequencyMhz(240)` as the first
statement in `setup()`. Read it back with `getCpuFrequencyMhz()` and log it (NFR-12, FR-60).
A readback other than 240 is logged at ERROR level. `esp_pm_configure()`, `esp_light_sleep_start()`,
`esp_deep_sleep_start()`, `beforeSleep()`, `afterWake()` are never referenced. A CI-style
check in the merge gate greps for them (quickstart §5).

## R6. TX power: verification method

**Decision**: after `begin()`, read `NimBLEDevice::getPowerLevel()` for `ESP_BLE_PWR_TYPE_ADV`,
`_SCAN` and `_DEFAULT`, and log all three in the boot banner. After authentication, also read
`esp_ble_tx_power_get(ESP_BLE_PWR_TYPE_CONN_HDL0 + n)` for the connection and log it. Every
value MUST be `ESP_PWR_LVL_P9` (7). Anything else is an ERROR line. This catches the
upstream bug (R1/P5) and any future regression.

## R7. Concurrency model

**Decision**: three application FreeRTOS tasks, all on core 1 (NimBLE host and the BT
controller are on core 0, `CONFIG_BTDM_CTRL_PINNED_TO_CORE=0`). The tick is 1 kHz
(`CONFIG_FREERTOS_HZ=1000`).

| Task | Prio | Period / trigger | Does | Never does |
|---|---|---|---|---|
| `input` | 5 | `vTaskDelayUntil` 1 ms | read 4 inputs, `keypad_core.tick(now, inputs, linkState)`, drive LEDs, push HID commands to the queue (non-blocking) | call the HID library, print, block |
| `hid` | 6 | queue receive, 10 ms timeout | **only caller of the HID library**: `press`/`release`/`releaseAll`/`clearBonds`/`wakeLink`; gate on `isPaired()` (FR-06); compute `LinkState` from `isConnected()`/`isPaired()`/`isBonded()` and publish it atomically; log BLE transitions | run input logic |
| `log` | 1 | ring-buffer drain | `Serial.write` of formatted lines | anything time-critical |

- `hid` has the higher priority, so a command posted by `input` goes to the stack in under
  1 ms (NFR-01). Blocking inside the library (notify retries `vTaskDelay(1)`) delays only
  `hid`, never input sampling (NFR-03).
- Log producers (`input`, `hid`, the NimBLE conn-param callback) write to a lock-free
  single-consumer ring buffer with drop-on-full and a dropped-line counter. They never wait
  on the UART (FR-60).
- The task watchdog stays on (`CONFIG_ESP_TASK_WDT_INIT=y`, 5 s, panic). `input` and `hid`
  subscribe with `esp_task_wdt_add()` and feed it every iteration (NFR-05).
- The Arduino `loop()` is unused and calls `vTaskDelete(nullptr)`.

**Alternatives considered**: a single `loop()` doing everything. Rejected because any
library block (P4 residue, notify retries) would stall input sampling and the sequencer.

## R8. Double-tap timing and randomness

**Decision**:
- The sequencer runs inside `keypad_core` against the injected `Clock`, ticked every 1 ms.
  The schedule is relative to the tick at which tap 1's key-down is emitted (t0):
  tap 1 up at t0 + hold, tap 2 down at t0 + gap, tap 2 up at t0 + gap + hold, where hold is
  `TAP_HOLD_MS` = 25 ms (D18; 40 ms before). A deadline fires on
  the first tick with `now − t0 ≥ offset` (wrap-safe unsigned arithmetic). Worst-case
  firmware error is 1 tick + task jitter, well under ±5 ms (NFR-02).
- Gap: uniform integer in [75, 100] (D20; [50, 100] under D18, [100, 250] under D17,
  [200, 400] before) using **rejection sampling** over the 32-bit `Random` (reject values
  ≥ 2³² − (2³² mod 26)), so there is no modulo bias (FR-32). On the device,
  `Random` wraps `esp_random()`. The hardware RNG is fed by RF noise while BLE is on.
- The host-side window [60, 115] ms (D20) absorbs ±7.5 ms connection-interval quantisation on
  each key-down (±15 ms margin, kept from D17).

**D18 tap hold (2026-12-04)**: with the 50 ms minimum gap, the 40 ms hold would leave the key
up for only 10 ms between the taps. That is less than two 7.5 ms connection intervals, and an
application that samples key state once per frame (~16.7 ms at 60 fps) could miss the release
and see one press.
- *Decision*: `TAP_HOLD_MS` = 25 ms (user choice). The key is down for 25 ms and up for at
  least 25 ms, each over three connection intervals, so tap 1's key-up and tap 2's key-down
  always go out in different connection events.
- *Alternatives*: keep 40 ms (10 ms up, rejected for the frame-sampling risk); 20 ms (30 ms
  up, but a few applications ignore very short presses).
- The host hold guidance follows: 25 ± 15 ms (AT-06).

**D20 gap minimum (2026-12-04)**: on Linux, with the D19 build, a double tap on `BTN_2`
pressed at a normal pace gave one character. The serial log
([log](logs/d20-linux-btn2-lost-tap.log), board time 65 580 ms) shows that sequence complete
and on time: down, up +25, down +55, up +80, each with the BLE stack within 1 ms. All 44
sequences of the run were complete (holds 24–25 ms, gaps 51–98 ms, no warning or drop). The
failing one had the second-shortest key-up between its taps, 30 ms (range 26–73 ms). An
application that samples key state at intervals misses a release shorter than its sampling
period with a probability that grows as the release gets shorter, and BLE delivery shifts each
event by up to 7.5 ms, so a 25–30 ms release is at risk.
- *Decision* (user choice, option A): gap [75, 100] ms, hold 25 ms unchanged, so the key-up
  between the taps is ≥ 50 ms, the same as between sequences (FR-37, D19).
- *Alternatives*: [75, 125] ms (keeps a 50 ms random spread, ~25 ms slower on average;
  rejected by the user); a longer hold (would need an even larger gap minimum for the same
  key-up); confirming first with `evtest` on the host (still possible; not needed for the
  decision because the device side is proven correct).
- Statistics: a uniform gap over [75, 100] has σ ≈ 7.5 ms; AT-06 guidance min < 85,
  max > 90, σ > 5 ms.
- **Retest (T089, 2026-12-04): hypothesis refuted.** With the D20 build a tap was lost again,
  in a complete, on-time sequence with a 70 ms key-up
  ([log](logs/d20-linux-btn2-check.log), board 350 621 ms; 105 sequences, all complete). The
  cause is still open: [OI-001](../../open-issues/OI-001-lost-tap-in-double-tap-on-linux.md).

## R9. Windows "first report after idle" behaviour

**Finding**: upstream primes after 800 ms without a report because "Windows selectively
suspends idle BLE HID devices … and drops the first packet". That was observed with the
library's own idle latency. With P1/P2 the link stays at 7.5 ms / latency 0, so it is unknown
whether Windows 11 still drops the first report.

**Decision**: spike step S5 measures it. On Windows 11, with priming fully off, wait
1 s / 5 s / 30 s, then press in single mode and in double-tap mode, 20 times each, and count
characters.
- **No loss** → the firmware never calls `wakeLink()`. P4 only removes the blocking prime.
- **Loss** → the core emits `HidSink::wake()` on the **raw** (pre-debounce) press edge of an
  idle channel. The `hid` task calls `wakeLink()`, which re-sends the unchanged current report
  about 25 ms (the debounce time) **before** the real key-down. That primes Windows without
  adding latency or touching held keys. Unit tests cover when `wake()` is emitted.

**Finding (2026-12-04, AT-06 under D17, Windows 11)**: no report is lost, but after ~2–3 s
without traffic the **first** report reaches the browser ~62–77 ms after the board handed it to
the stack. Tap 1's key-down and key-up (sent 40 ms apart) then arrive together, ~1 ms apart, in
all 50 presses of [run 3](logs/at06-windows-d17-run3-keytest.tsv); tap 2 is on time. The board
log shows the link at 7.5 ms / latency 0 throughout and every report handed over within 1 ms, so
the delay is outside the firmware's key path; the Windows host or its radio is the prime
suspect. With presses ~1.7 s apart (the [200, 400] run) it was rare. **Linux check (same day,
same build, same ~3 s spacing)**: host intervals mean 180.0 ms against the board's 180.0, tap-1
holds normal, so the delay is on the Windows side, not in the board. Not yet checked: the Windows
Bluetooth adapter's power settings, or another Bluetooth adapter on the Windows PC.
Possible firmware lever: `WAKE_ON_RAW_PRESS` (T032, `wakeLink()`), but it gains only the 25 ms
debounce time, less than the observed delay. Periodic keep-alive reports are forbidden (NFR-04).

**D18 consequence (2026-12-04)**: with the [50, 100] ms gap, a tap 1 delayed by ~62–77 ms
reaches the Windows host at about the same time as tap 2. The board sends the four reports in
order on one characteristic, so the host still receives down, up, down, up in order, and the
character count is unaffected; the host-side intervals and holds are not meaningful.
**Decision**: accepted as known limitation KL1 (requirements §8.3) while the keypad is used on
Linux. On Windows, AT-06 and AT-15 check the character count and the device log only. No
firmware change: the levers above stay rejected or insufficient. Revisit if Windows becomes a
primary host (adapter power settings, another adapter).

## R10. Native unit tests on macOS

**Decision**: `[env:native]`: `platform = native`, `test_framework = unity`,
`build_flags = -std=gnu++17 -Wall -Wextra -Werror`, `lib_ignore = HijelHID_BLEKeyboard,
NimBLE-Arduino`, `test_build_src = no`. Only `lib/keypad_core` is compiled (requirements §7.5).
Apple clang from the Xcode Command Line Tools. `keypad_core` has a `library.json` with
`"platforms": "*"` and its own `-Wall -Wextra -Werror` build flags, so the same warning level
applies on both targets. The vendored HID library and NimBLE are excluded from
`-Werror` (NFR-09 covers *project* code). PlatformIO Core 6.2.0 is the verified version on
the development Mac. The Unity version that PlatformIO resolves on the first run is
pinned in `platformio.ini` (NFR-10).

## R11. Pairing reset at boot (FR-08)

**Decision**: BLE starts at once on every boot, so NFR-06 is not delayed. `boot_gesture` in the
core samples both buttons from the first tick. If both read pressed at boot and stay pressed
(debounced) until boot + 3000 ms, it emits one `ClearBonds` command. The `hid` task calls
`clearBonds()`, which also unpairs a host that reconnected within those 3 s, and the
status LED shows *pairing mode* from that tick. A button pressed at boot starts its channel
in `WaitRelease`, whatever the gesture outcome. If either button is released before
3000 ms, the gesture aborts and the bonds are kept.

## R12. Diagnostics content source

**Decision**: the library's own log is set to `HIDLogLevel::Off`, because it writes `Serial`
synchronously from the caller's task. All FR-60 lines are produced by the firmware:
- boot banner: `FW_VERSION`, `ESP.getChipModel()`, `getChipRevision()`, `getCpuFrequencyMhz()`,
  `NimBLEDevice::getAddress()`, TX power readback (R6), modem-sleep result (R4);
- BLE events from `hid`-task state edges: advertising (not connected), connected,
  authenticated, disconnected;
- connection parameters from the P3 callback;
- key events from the `hid` task when the library is called, with `millis()` plus the core's
  t0 and the mode;
- switch changes from the core's debounced events.

## R13. Minimum key-up between double taps (D19)

**Finding (2026-12-04, Linux, both the [100, 250] and the [50, 100] builds)**: pressing
`BTN_1` very fast in double-tap mode sometimes gives an odd number of characters. The core
emits exactly down, up, down, up per sequence, but a press confirmed on or just after the tick
of tap 2's key-up started the next sequence at once (`poll()` ends the sequence, then `step()`
starts the next one in the same tick). The host then saw `up(1)` and `down(1)` 0–8 ms apart,
and at a 7.5 ms connection interval usually in the same connection event. Applications that
sample key state once per frame (~16.7 ms at 60 fps), or that treat a release followed within
~1 ms by a press of the same key as autorepeat (a common X11 client heuristic, used for
example by SDL), merge the two taps. Inside a sequence the key-up is ≥ 25 ms (D18), and in
single mode debounce keeps it ≥ 25 ms, so only the time between sequences was unbounded. An
earlier AT-08 run already logged a press confirmed 7 ms after a sequence ended.

**Decision**: FR-37: at least `DOUBLE_REPEAT_GAP_MS` = 50 ms from tap 2's key-up to the next
tap 1's key-down of the same button. A press confirmed earlier waits in a new `Deferred` state
of `KeyChannel` and starts its sequence when the 50 ms have passed. 50 ms is about three
frames at 60 fps and more than six connection intervals, and far above the ~1 ms autorepeat
heuristic (user choice: acceptable for the use case).

**Alternatives considered**:
- *Drop the early press* (treat it like a press during the sequence): simpler, but some fast
  presses would produce nothing at all; rejected by the user in favour of deferral.
- *Delay in the `hid` task*: would put timing outside the tested core and need its own clock
  handling; rejected (Constitution II, III).
- *A shorter minimum (e.g. 25 ms, as inside a sequence)*: enough for the autorepeat heuristic
  and the radio, but close to one to two frames for frame-sampling applications; 50 ms costs
  nothing in the use case.

**Remaining risk**: a report silently dropped by the library after ~20 ms of failed
`notify()` (its own log is off, R12) would also give an odd count. AT-22 compares the host's
count with the device log, which separates the two causes.

## R14. Single mode as a pedal (D21)

**Requirement (2026-12-05, user)**: in single mode a press sends one tap, key press then key
release, like a pedal, with the same timings as double-tap mode. Holding the button must not
produce more: a button held for 10 s gives one press/release (constitution v1.1.0, V).

**Decision**: model a single tap as a **sequence of one tap** in the existing `KeyChannel`
state machine. The mode of the press (`seqMode`) is fixed at the press edge; the start goes
through the same `Deferred` check (FR-37) and the same `Tap1Down` deadline (`TAP_HOLD_MS`) as
tap 1 of a double tap; a single tap ends at its key-up and records `lastUp`. The 50 ms minimum
key-up applies in both modes and across a mode change (user choice). `SingleHeld` and
`onSwitchOn()` go away.

**Why the 50 ms also matters in single mode**: before D21 the key-up between two single-mode
presses was at least the release debounce (25 ms). With a tap the key goes up 25 ms after the
confirmed press, while the button may still be down; the release and the next press then take
two more debounce periods, so the next key-down can come about 25 ms after the tap's key-up,
the same short key-up that D19 and D20 removed from double-tap mode. FR-37 lifts it to 50 ms
without dropping presses.

**Alternatives considered**:
- *A separate single-tap state machine or a `SingleTap` state*: duplicates the hold deadline,
  the deferral and the cancel logic that double taps already have, and the tests for them.
- *Keep mirroring, with a minimum or maximum hold*: does not meet the requirement (a long
  hold would still be a long key-down and start host autorepeat).
- *Send the tap from the `hid` task* (down, timed up): timing outside the tested core;
  rejected for the same reasons as in R13 (Constitution II, III).
- *Apply only the hold, not the 50 ms gap*: offered to the user and rejected; timings are the
  same as for double taps.

**Remaining risk**: OI-001 (a tap of a correct double tap sometimes lost on Linux) is open; if
its hypothesis H1 (25 ms hold too short after radio jitter) is confirmed, single taps are
affected the same way and `TAP_HOLD_MS` changes for both modes. AT-23 compares the host count
with the device log for fast single taps. Left as is for now (user decision).

## Spike plan (requirements §7.4, first task)

| Step | Check | Pass |
|---|---|---|
| S1 | Unpatched 0.6.0 + NimBLE 2.5.2 on `esp32dev`: pair with Windows 11 and Linux, type `1` | pairs, types |
| S2 | CPU readback | 240 MHz |
| S3 | `custom_sdkconfig` modem sleep off builds on macOS; generated sdkconfig line; `esp_bt_sleep_disable()` result | builds; `# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set`; `ESP_ERR_NOT_SUPPORTED` |
| S4 | TX readback before and after P5 | before: P6 (bug confirmed); after: P9 on ADV/SCAN/DEFAULT/CONN |
| S5 | Windows first-report loss at latency 0 after 1/5/30 s idle, priming off | decides R9 branch |
| S6a | Before main implementation (Constitution workflow gate 1): granted parameters per host, unpatched vs P1 only, idle 60 s, read by the spike sketch | with P1: no change during idle |
| S6b | After US3: granted parameters per host with P1–P5, idle 60 s, read from the `CONN` log lines | no `CONN` line during idle, latency 0 |

Record the results in this file under "Spike results". After S6a, record the HID library
decision and its evidence in `plan.md` ("Spike outcome"), and update the Constitution Check if
any step changes a decision.

### Spike results

#### S3: `custom_sdkconfig` hybrid build on macOS (T007, 2026-12-03): **PASS after two fixes**

Host: macOS (Darwin 25.6.0), PlatformIO Core 6.2.0.post1. Command: `pio run -e spike`.

| Attempt | Platform | Result |
|---|---|---|
| 1 | 55.03.39 | First-run tool install race: `FileNotFoundError …/packages/tool-esp-rom-elfs/tools.json`, then `OSError: Directory not empty …/tools/tool-cmake/…`. |
| 2, 3 | 55.03.39 | `ModuleNotFoundError: No module named 'SCons.Tool.FortranCommon'` at `firmware.elf`, every time. |
| 4 | 55.03.313 | First-run toolchain not found by CMake (`xtensa-esp32-elf-gcc … not found in the PATH`); tools were installed during the run. |
| 5 | 55.03.313 | `FileExistsError … managed_components/chmorgan__esp-libhelix-mp3`: leftovers of attempt 4 in the project root. Removed `managed_components/`, `CMakeLists.txt`, `dependencies.lock`, `sdkconfig.*`, `.dummy/`. |
| 6 | 55.03.313 | Build **succeeded**, but the generated `sdkconfig.spike` still had `CONFIG_BTDM_CTRL_MODEM_SLEEP=y`: PlatformIO parsed `custom_sdkconfig` as `''`, because the indented `# CONFIG_… is not set` line is an ini comment. |
| 7 | 55.03.313 | `custom_sdkconfig = CONFIG_BTDM_CTRL_MODEM_SLEEP=n`: build **succeeded** in about 5 minutes (hybrid compile); later builds take about 20 s. |
| 8 | 55.03.313 | Added `#error` if `CONFIG_BTDM_CTRL_MODEM_SLEEP` is set to the spike (same guard as T039): build succeeds. |

**Root cause of attempts 2–3**: a version conflict over the single
`~/.platformio/packages/tool-scons` directory. PlatformIO Core 6.2.0.post1
(`platformio/dependencies.py`) requires SCons **4.11.1**. Platform 55.03.39 (`platform.json`
→ `tool-scons` `package-version` 4.40801.0, installed through `platform.py`
`COMMON_IDF_PACKAGES` whenever `custom_sdkconfig` adds `espidf`) requires **4.8.1**. The
hybrid compile starts a nested `pio run` from inside the running SCons; the nested run's
version check deletes and reinstalls `tool-scons`, so the outer SCons loses its own modules.
The same diagnosis is reported on the PlatformIO forum ("…No module named
'SCons.Tool.FortranCommon'"). Fix: platform 55.03.313, which pins SCons 4.11.1 (R3).

**Generated sdkconfig**: `sdkconfig.spike` in the project root (one file per environment:
`sdkconfig.<env>`, so `sdkconfig.esp32dev` for the firmware). It contains
`# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set` (line 1139). The rebuilt framework header that
the build uses, `~/.platformio/packages/framework-arduinoespressif32-libs/esp32/dio_qspi/include/sdkconfig.h`,
no longer defines `CONFIG_BTDM_CTRL_MODEM_SLEEP`, and `libbt.a` was rebuilt. Note: the
hybrid compile writes into the global framework package, not only into the project.

**Runtime** (board ESP32-D0WD-V3 rev v3.1, MAC b0:a7:32:2f:95:bc, flashed 2026-12-03):

```text
SPIKE S2 cpu=240MHz
[HijelHID] TX power set to level 8 (9 dBm).
SPIKE tx adv=6
SPIKE tx scan=6
SPIKE tx default=6
SPIKE S3 esp_bt_sleep_disable=ESP_ERR_NOT_SUPPORTED
```

- **S2 PASS**: CPU readback 240 MHz (NFR-12).
- **S3 PASS**: modem sleep compiled out; `esp_bt_sleep_disable()` returns
  `ESP_ERR_NOT_SUPPORTED`, as expected (NFR-12, Constitution IV).
- **S4 "before" CONFIRMED**: TX is `ESP_PWR_LVL_P6` (6) on ADV, SCAN and DEFAULT, while the
  library logs "9 dBm". This is the upstream unit bug that P5 fixes (FR-05, R1).

#### S1: pair and type, unpatched 0.6.0 (T008, 2026-12-03): **PASS on Windows 11 and Linux**

Build: `[env:spike]` with P1 reverted in the working tree (upstream 0.6.0 behaviour), switch
1 OFF, Just Works pairing. Each host was the only one connected; the previous host forgot
the device first (a bonded host reconnects within ~2 s of a disconnect and keeps the board
from advertising to others).

| Host | Pairs | Types `1` | Notes |
|---|---|---|---|
| Windows 11 | yes | yes | Settings → Bluetooth & devices; no PIN. |
| Linux | yes | yes | `bluetoothctl pair/trust/connect`. |
| macOS (extra, not a target OS) | yes | yes | Every press typed `1`. |

#### S6a "without patch" half: granted parameters, unpatched, idle (T008, 2026-12-03)

Read by the spike every 500 ms (`SPIKE CONN`). Log:
[logs/t008-spike-unpatched.log](logs/t008-spike-unpatched.log).

| Host | After pairing | After 5 s idle (library request) | Held while idle | On the first key after idle |
|---|---|---|---|---|
| Windows 11 | 60 ms / 0 / 9.6 s → 7.5 ms / 0 / 3 s | 15 ms / **4** / 6 s | ≥ 60 s | back to 7.5 ms / 0 within ≤ 750 ms (500 ms sampling) |
| Linux | 48.75 ms / 0 / 420 ms → 7.5 ms / 0 / 3 s | 15 ms / **4** / 6 s | ≥ 60 s | back to 7.5 ms / 0 within ≤ 650 ms |
| macOS (extra) | 18.75 ms / 0 / 720 ms → 15 ms / 0 / 720 ms | 15 ms / **4** / 6 s | ~110 s, until disconnect | **never**: refused 3 re-requests during ~30 presses ("Host still at latency 4 … (3/3)", then "falling back to 15.00ms"). On a later connection macOS ignored the idle request and stayed at latency 0. |

Format: interval / peripheral latency / supervision timeout.

**Finding**: unpatched, the library's idle power saving (R1) moves every host to latency 4
after 5 s idle (`HID_IDLE_THRESHOLD_MS`). Windows and Linux restore latency 0 only after a
key press, so the first press after each pause goes out over the slow link, and a fresh
connection is already slow before the first key ("Link at latency 4 after connect — waking
it before the first key"). macOS may keep latency 4 for the whole connection. This is the
behaviour P1 removes (NFR-04).

#### S6a "with patch" half: P1 only, idle (T010, 2026-12-03): **PASS on Windows 11 and Linux**

Same spike, rebuilt with P1. Log: [logs/t010-spike-p1.log](logs/t010-spike-p1.log).

| Host | Granted after authentication | Idle | Change during idle |
|---|---|---|---|
| Windows 11 (bonded reconnect after reflash) | 15 ms / 4 / 6 s (the host's cached values) → 7.5 ms / 0 / 3 s within 0.5 s | ~5 min (22:09:23–22:15:02) | **none** |
| Linux (fresh pairing) | 48.75 ms / 0 / 420 ms → 7.5 ms / 0 / 3 s | 62 s | **none** |

**Comparison with the unpatched baseline (T008)**: unpatched, both hosts were at latency 4 /
6 s timeout from 5 s idle onwards. With P1 the link keeps 7.5 ms / latency 0 / 3 s for the
whole idle period. Gate passed: no R1 switch needed.

**Note for P2**: a bonded Windows host resumes with the parameters of its previous connection
(here the slow idle ones), so the request after authentication (kept by P2) is what restores
full rate.

#### S5: Windows 11 first report after idle, no priming (T030, 2026-12-03): **PASS, no loss**

Build: full firmware with P1–P5, `cfg::WAKE_ON_RAW_PRESS = false` (no `wakeLink()` calls).
Host: Windows 11, `tools/keytest.html` in the browser. Board log:
[logs/t030-windows-s5.log](logs/t030-windows-s5.log). Idle times are read from the board's
`KEY` timestamps, not timed by hand.

| Run | Presses | Idle before each press | Lost on the host | Firmware latency |
|---|---|---|---|---|
| Free typing, single and double mode | 60 key-1 downs counted in the page window | 1 press after 160 s, 6 after 0.8–2.6 s, the rest < 0.8 s | **0**: page and board agree on 54 same-key intervals < 1 s (min 164.9 / 169 ms, max 915 / 913 ms, mean 453.2 / 456.8 ms) | 0 ms for all 260 key events |
| Top-up, single mode | 10 (page table) of 20 logged (two rounds) | ~10 s each; round starts after 209 s and 28 s | **0**: 10 `down` rows in the page for the 10 presses of the second round | 0 ms |

Deviation from the protocol: not 20 presses per 1 s / 5 s / 30 s bucket in both modes. Long
idle is covered by 3 presses (28 s, 160 s, 209 s) and the 5–30 s range by 20 presses at
~10 s, single mode; double mode after idle was not counted separately. With the link held at
7.5 ms / latency 0 (P1, P2), the upstream "Windows drops the first report after 800 ms"
behaviour did not appear.

**R9 decision**: no loss, so the firmware never calls `wakeLink()`. `WAKE_ON_RAW_PRESS` stays
`false`, and T032 is not needed. P4's `wakeLink()` stays in the library unused. AT-06 in T034
re-checks double mode after idle.

#### S6b and S4 "after": full firmware P1–P5, idle (T041, 2026-12-03)

`CONN` lines come from the P3 callback. Format: interval / latency / supervision timeout.

| Host | At connect | After authentication | Idle | `CONN` lines during idle | TX readback |
|---|---|---|---|---|---|
| Windows 11 (bonded reconnect after reset) | 7.5 ms / 0 / 3 s | 7.5 ms / 0 / 3 s | 72 s ([log](logs/t041-windows-s6b.log)); also ~20 min of use with idle stretches of 160–500 s before it ([log](logs/t030-windows-s5.log)) | **none** | ADV, SCAN, DEFAULT `P9`; connection `P9` |
| Linux (bonded reconnect after flash; fresh pairing at 356 s) | 7.5 ms / 0 / 3 s (bonded); 48.75 ms / 0 / 420 ms (fresh pairing, host's choice) | 7.5 ms / 0 / 3 s; the fresh pairing reached it 0.6 s after authentication | 163 s after the first connect and 219 s after the fresh pairing ([log](logs/t041-linux-s6b.log)) | **none** | ADV, SCAN, DEFAULT `P9`; connection `P9` |

**S4 "after"**: TX is `ESP_PWR_LVL_P9` (+9 dBm) on ADV, SCAN, DEFAULT and the connection
(`I BOOT tx adv=P9 scan=P9 default=P9`, `I CONN tx=P9`), up from `P6` before P5 (T007). FR-05
confirmed.

Compared with T008 (unpatched: latency 4 / 6 s after 5 s idle) and T010 (P1 only: no change
during idle), the full firmware keeps 7.5 ms / latency 0 from connect onward and requests
nothing during idle (NFR-04).
