# BLE Two-Key Keypad: Firmware Requirements

| | |
|---|---|
| Document version | 1.10 (D21 single mode sends one tap per press) |
| Date | 2026-12-05 |
| Target hardware | ESP32 dev board with ESP-WROOM-32 module, USB-C |
| Target hosts (keyboard users) | Windows 10/11, Linux (BlueZ) |
| Development host | macOS (Apple Silicon or Intel) |
| Intended use | Input for GitHub Spec Kit (`/speckit-specify`, `/speckit-plan`) and Claude Code |

Keywords **MUST**, **SHOULD** and **MAY** have their usual RFC 2119 meaning.
Each requirement has an ID (FR-*, NFR-*, AT-*). Keep these IDs in the spec, the plan, the tasks and the code comments.

---

## 1. Purpose and scope

The product is a two-key Bluetooth Low Energy keyboard.

- Button 1 types the character `1`, button 2 types `2`.
- Each button has its own toggle switch. When the switch is OFF, the button works in **single mode**, like a pedal: one physical press makes the keyboard send one tap of its key (press, then release 25 ms later), however long the button is held (D21). When the switch is ON, the button works in **double-tap mode**: one physical press makes the keyboard send two taps of its key, with a random pause of 75–100 ms between them.
- Two LEDs show which buttons are in double-tap mode.
- The keyboard pairs with Windows and Linux computers as a standard BLE HID keyboard, with no drivers.
- The board is powered through its USB-C connector. There is no battery, so the firmware never trades responsiveness or link quality for lower power consumption (NFR-12).

---

## 2. Hardware

### 2.1 Board

- Generic ESP32 development board with an **ESP-WROOM-32** module (classic ESP32, Bluetooth 4.2 BR/EDR + BLE).
- USB-C connector with an on-board USB-UART bridge (CH340 or CP2102), used for flashing and serial logs.
- On-board blue LED "D2" on GPIO2, and BOOT and EN buttons. The board will usually sit in an enclosure, so the Bluetooth status LED is an external LED (GPIO21).
- PlatformIO board ID: `esp32dev`.

### 2.2 Power

- 5 V through the board's USB-C connector, from a charger, a power bank or a computer USB port.
- No battery. Power consumption is not a design goal and is not limited in any way. Every power-saving feature of the chip, the framework and the libraries MUST be off (NFR-12). The device runs at full CPU speed and full radio activity all the time.
- Power banks: some power banks switch off when the load current is low. The ESP32 with the radio active and no sleep draws enough current (typically 80–130 mA) for most power banks, but a power bank that still switches off is a host-side issue, not a firmware defect.

### 2.3 Pin map

All inputs use the internal pull-up and are **active LOW**. All outputs are **active HIGH**.

| Signal | GPIO | Direction | Wiring | Active state |
|---|---|---|---|---|
| `BTN_1` | 32 | Input | Momentary push button between GPIO and GND | LOW = pressed |
| `BTN_2` | 33 | Input | Momentary push button between GPIO and GND | LOW = pressed |
| `SW_DOUBLE_1` | 25 | Input | SPST toggle switch between GPIO and GND | LOW (closed) = double-tap mode ON for key `1` |
| `SW_DOUBLE_2` | 26 | Input | SPST toggle switch between GPIO and GND | LOW (closed) = double-tap mode ON for key `2` |
| `LED_DOUBLE_1` | 18 | Output | GPIO → 330 Ω–1 kΩ resistor → LED anode, LED cathode → GND | HIGH = LED on = double-tap mode ON for key `1` |
| `LED_DOUBLE_2` | 19 | Output | GPIO → 330 Ω–1 kΩ resistor → LED anode, LED cathode → GND | HIGH = LED on = double-tap mode ON for key `2` |
| `LED_STATUS` | 21 | Output | GPIO → 330 Ω–1 kΩ resistor → LED anode, LED cathode → GND | HIGH = LED on (Bluetooth status, FR-43) |
| `LED_BOARD` | 2 | Output | On-board LED "D2", no external wiring | HIGH = LED on (mirrors `LED_STATUS`) |

### 2.4 Pins that must not be used

- GPIO 0, 5, 12, 15: strapping pins. GPIO12 pulled high at reset breaks boot. GPIO2 is a strapping pin too but is allowed as the on-board LED output.
- GPIO 6–11: connected to the SPI flash.
- GPIO 1 and 3: UART0, used for flashing and logs.
- GPIO 34–39 for buttons or switches: input-only pins without internal pull-ups.

### 2.5 Electrical limits

- Current per LED output pin: 10 mA maximum (set by the series resistor). This limit protects the GPIO and is not a power-saving measure, so it stays.

---

## 3. Functional requirements

### 3.1 Bluetooth and HID

- **FR-01** The device MUST act as a BLE HID keyboard (HID over GATT) and pair with Windows 10/11 and Linux (BlueZ) with no drivers.
- **FR-02** The advertised device name MUST be `DotaKeypad`, and the manufacturer string MUST be `DIY`. Both are set in `config.h`. The name is at most 29 characters.
- **FR-03** Pairing MUST use "Just Works" security (no passkey). Bonding keys MUST be stored in non-volatile memory, so a paired host reconnects automatically after the device restarts.
- **FR-04** After a disconnect, the device MUST start advertising again and accept a reconnection from a bonded host with no user action.
- **FR-05** The firmware MUST set the BLE transmit power explicitly to the maximum, +9 dBm, for advertising, scan response and every connection, and MUST NOT lower it at any time. With HijelHID_BLEKeyboard this is `setTxPower(8)`. Reason: on an earlier project the user saw connection failures at the default power level.
- **FR-06** While no host is connected **and** authenticated, key events MUST be dropped, not queued. The LEDs MUST keep working (FR-41).
- **FR-07** On disconnect, the firmware MUST cancel any running sequence (single tap or double tap, FR-22) and release all keys, so no key is stuck when the host reconnects.
- **FR-08** Pairing reset: if `BTN_1` and `BTN_2` are both held at power-up or reset, and stay held for `PAIRING_RESET_HOLD_MS` = 3000 ms, the firmware MUST clear all stored bonds and enter pairing mode (FR-43): it advertises and accepts a new host. `LED_STATUS` switches to the fast blink as soon as the 3 s are reached, as confirmation. No key events are sent for buttons that are already held at boot: each such button produces key events only after it has been released once. If either button is released before 3 s, the device starts normally and keeps its bonds.
- **FR-09** Connection parameters: on every connection, and again whenever the host applies slower values (at most 3 times per connection, so a host that refuses does not cause an endless loop), the device MUST request the fastest link: connection interval 7.5 ms (min = max = 6 units), slave (peripheral) latency 0, supervision timeout 3000 ms. The device MUST NOT request a longer interval or a non-zero latency at any time, including after idle periods (NFR-04, NFR-12). The host decides the final values. The firmware logs them (FR-60).

### 3.2 Key mapping

- **FR-10** `BTN_1` MUST send HID usage 0x1E (Keyboard `1` and `!`, top row). `BTN_2` MUST send HID usage 0x1F (Keyboard `2` and `@`, top row). No modifiers. Numeric keypad keys MUST NOT be used.
- **FR-11** The two buttons MUST work independently, in any combination of states and modes. Example: `1` sends a single tap while `2` runs a double-tap sequence. The HID input report always carries every key that is currently down.

### 3.3 Single mode (switch OFF)

- **FR-20** In single mode a debounced **press edge** MUST send one tap at once, like a pedal: key-down, hold for `TAP_HOLD_MS` (FR-31), key-up (D21). The tap does not wait for the button to be released. Holding or releasing the button MUST NOT affect the tap: one press gives exactly one tap, however long the button is held. The host sees the key down for `TAP_HOLD_MS` only, so host autorepeat does not start, and the firmware MUST NOT generate repeats itself.
- **FR-21** The mode of a press is the one read at its debounced press edge. If the switch turns ON while a single tap runs, or while its start is deferred (FR-37), the single tap MUST finish as it started; that press MUST NOT start a double-tap sequence, even if the button is still held afterwards. The new mode applies from the next press (D21).
- **FR-22** A single tap is a **sequence** of one tap. Everything FR-34, FR-36 and FR-37 say about a sequence applies to it: a new press of the same button while its single tap runs or its start is deferred is ignored, not queued; a link drop cancels it and releases all keys; and the minimum key-up between two sequences of the same button applies whatever their modes (single after single, single after double, double after single) (D21).

### 3.4 Double-tap mode (switch ON)

- **FR-30** In double-tap mode, a debounced **press edge** MUST start a double-tap sequence at once: tap 1, wait, tap 2. The sequence does not wait for the button to be released.
- **FR-31** Each tap is key-down, then hold for `TAP_HOLD_MS` = 25 ms (D18), then key-up. The value is set in `config.h`.
- **FR-32** The interval from the key-down of tap 1 to the key-down of tap 2 MUST be a uniformly distributed random integer number of milliseconds in [`DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS`] = [75, 100], inclusive (D20). A new value is drawn for every sequence from the hardware random number generator (`esp_random()`). Both limits are set in `config.h`.
- **FR-33** Holding or releasing the button MUST NOT affect a running sequence. Double-tap mode has no repeat: one press gives exactly two taps.
- **FR-34** A new press of the **same** button while its sequence is running, or while its start is deferred (FR-37), MUST be ignored, not queued. A press of the other button is processed normally.
- **FR-35** If the switch turns OFF while a sequence is running, the sequence MUST finish (both taps are sent). A press that started in double-tap mode never produces a single-mode key-down, even if the button is still held afterwards. The new mode applies from the next press.
- **FR-36** If the BLE link drops during a sequence, or while its start is deferred (FR-37), the sequence MUST be cancelled and all keys released (FR-07).
- **FR-37** Between two sequences of the same button, the key MUST stay up for at least `DOUBLE_REPEAT_GAP_MS` = 50 ms, measured from the last key-up of the previous sequence (tap 2 of a double tap, or the only tap of a single tap) to the first key-down of the next (D19, D21). This applies in both modes and across a mode change (FR-22). A press confirmed earlier than that is not dropped: its sequence starts (tap 1 key-down) as soon as the 50 ms have passed. While the start is deferred, the mode stays the one read at the confirmed press (FR-21, FR-35), releasing the button changes nothing (FR-20, FR-33), further presses are ignored (FR-34), and a link drop cancels it (FR-36). The other button is never delayed (FR-11). The value is set in `config.h`; it keeps its name although it now applies to single taps too (D21).

### 3.5 Mode switches and LEDs

- **FR-40** The switches MUST be read continuously, with the same debounce as the buttons (FR-51). A change MUST take effect within 50 ms.
- **FR-41** `LED_DOUBLE_n` MUST be HIGH while `SW_DOUBLE_n` is ON (double-tap mode) and LOW otherwise. It MUST follow a debounced switch change within 50 ms. This MUST work regardless of the BLE state: before pairing, while advertising, while connected and while disconnected.
- **FR-42** At boot, the firmware MUST drive all LED outputs (`LED_DOUBLE_1`, `LED_DOUBLE_2`, `LED_STATUS`, `LED_BOARD`) LOW first. It then sets the mode LEDs from the switch states once the inputs are read. A wrong LED state MUST NOT be visible for more than 50 ms.
- **FR-43** `LED_STATUS` MUST show the Bluetooth state:
  - **pairing mode** (no bonded host stored, for example on first start or after FR-08): fast blink at 4 Hz (125 ms on, 125 ms off);
  - **waiting for a bonded host** (advertising, or connected but not yet authenticated, with at least one bond stored): slow blink at 1 Hz (500 ms on, 500 ms off);
  - **connected and authenticated** (`isPaired()` true): steady on.

  `LED_BOARD` MUST mirror `LED_STATUS`. Blink timings are set in `config.h`. The pattern MUST change within 100 ms of a state change.

### 3.6 Inputs

- **FR-50** Buttons and switches use `INPUT_PULLUP`. LOW means pressed or ON.
- **FR-51** Debounce: a new input state is accepted only after the input has been stable for `DEBOUNCE_MS` = 25 ms. The value is set in `config.h` and applies to buttons and switches.
- **FR-52** Glitches shorter than `DEBOUNCE_MS` MUST NOT produce key events or LED changes.

### 3.7 Diagnostics and test tools

- **FR-60** The firmware MUST log to the serial port (UART0, 115200 baud). The log MUST include:
  - at boot: firmware version, chip model and revision, CPU frequency, BLE MAC address, TX power setting;
  - BLE events: advertising, connected, authenticated, disconnected;
  - the connection parameters in use (interval, latency, supervision timeout): at connect and at every update;
  - every key event, with a millisecond timestamp, the key, down or up, and the mode;
  - every debounced switch change.

  The log level is set at compile time (build flag), INFO by default. Logging MUST NOT block the input path.
- **FR-61** The repository MUST contain `tools/keytest.html`: one self-contained HTML file with no external dependencies, for measuring timing on the host. It MUST:
  - record `keydown` and `keyup` events for keys `1` and `2` with `performance.now()` timestamps;
  - show an event table: time, key, down or up, hold duration, interval since the previous key-down of the same key;
  - mark OS autorepeat events (`event.repeat`) and leave them out of the statistics;
  - show min, max, mean and standard deviation of the intervals between key-downs of the same key that are under 1000 ms apart, separately for `1` and `2`;
  - have a Clear button;
  - work in current Chrome, Firefox and Edge on Windows and Linux, and in Safari and Chrome on macOS (used for quick checks during development).

---

## 4. Non-functional requirements

- **NFR-01 Responsiveness.** The firmware MUST hand the HID report to the BLE stack within 5 ms of a debounced press or release edge. The one exception is tap 1 of a sequence (single or double, FR-22) whose start is deferred by FR-37: it MUST be handed over within 5 ms of the end of the deferral (D19, D21). End-to-end latency also depends on the BLE connection interval.
- **NFR-02 Timing accuracy.** On the device (firmware timestamps in the log), tap hold (single and double-tap mode) and tap-to-tap interval MUST be within ±5 ms of their target. On the host (`tools/keytest.html`), double-tap intervals SHOULD be in [60, 115] ms; the wider range allows for BLE connection-interval jitter. Occasional host-side outliers do not fail this requirement (D15). On Windows the host-side window does not apply after an idle pause (known limitation KL1, §8.3).
- **NFR-03 Non-blocking design.** The input, debounce and sequencer path MUST NOT use `delay()` or busy waits. Use `millis()`-based state machines, FreeRTOS timers or tasks. Inputs MUST be sampled at least every 2 ms.
- **NFR-04 No idle slowdown.** The BLE link MUST stay at the parameters of FR-09 no matter how long the keyboard is idle. HijelHID_BLEKeyboard's idle radio power saving (after 5 s without key events it requests slave latency 4 and an interval of at least 15 ms) MUST be disabled. The library has no public API or overridable define for this (see 7.3), so the plan MUST pick one of these, in this order:
  1. Use a fork of HijelHID_BLEKeyboard, pinned to a commit, where the idle power saving is removed (the idle timer never sends the idle parameter request). Keep the patch minimal and describe it in the plan.
  2. Use fallback 1 of section 7.4 (HID directly on NimBLE-Arduino), where the firmware controls the connection parameters itself.

  Sending fake or empty key reports to keep the library "busy" MUST NOT be used. A press after any idle period MUST NOT be lost, and its double-tap interval MUST meet NFR-02.
- **NFR-05 Reliability.** 8 hours of continuous connection with periodic use: no resets, no stuck keys, no lost or duplicated presses. The task watchdog stays enabled.
- **NFR-06 Reconnect.** After the board is power-cycled, a bonded host MUST reconnect within 10 s with no user action.
- **NFR-07 Configuration.** All pins, timings (`DEBOUNCE_MS`, `TAP_HOLD_MS`, `DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS`, `DOUBLE_REPEAT_GAP_MS`, `PAIRING_RESET_HOLD_MS`, status LED blink periods), the device name, the manufacturer, the TX power level and the log level MUST be in `include/config.h`.
- **NFR-08 Testable logic.** Debouncing, the single/double-tap state machine, the sequencer and the LED logic MUST be plain C++ with no Arduino or BLE dependencies. The clock, random source and HID output are passed in as interfaces. Unity unit tests in a PlatformIO `native` environment MUST cover FR-08 (gesture timing and the held-at-boot rule), FR-11, FR-20–FR-37, FR-41, FR-43 (pattern selection) and FR-51–FR-52.
- **NFR-09 Build quality.** `pio run -e esp32dev` and `pio test -e native` MUST pass. Project code MUST compile without warnings with `-Wall -Wextra`.
- **NFR-10 Reproducibility.** Versions of the platform and all libraries MUST be pinned in `platformio.ini`.
- **NFR-11 Radio.** Wi-Fi MUST stay off. Only BLE is used.
- **NFR-12 No power saving.** The firmware MUST NOT use any power-saving feature:
  - The CPU runs at 240 MHz all the time (`setCpuFrequencyMhz(240)` at boot, checked with `getCpuFrequencyMhz()` and logged, FR-60).
  - No ESP-IDF power management: `esp_pm_configure()` MUST NOT be called, so there is no dynamic frequency scaling and no automatic light sleep.
  - No light sleep and no deep sleep: `esp_light_sleep_start()`, `esp_deep_sleep_start()`, and the library's `beforeSleep()` and `afterWake()` MUST NOT be used.
  - Bluetooth controller modem sleep MUST be off. The plan MUST check the framework's `sdkconfig` (`CONFIG_BTDM_CTRL_MODEM_SLEEP`, `CONFIG_BT_CTRL_MODEM_SLEEP`). If it is on, turn it off with pioarduino `custom_sdkconfig` in `platformio.ini`, and record the result in the plan.
  - BLE link at full rate all the time (FR-09, NFR-04). TX power at the maximum all the time (FR-05).
  - Advertising MUST run continuously while no host is connected, with no timeout and no switch to slow advertising. The advertising interval SHOULD be 20–30 ms. If the HID library does not allow setting it, set it through `NimBLEDevice::getAdvertising()` after `begin()`, or record in the plan why it cannot be set.

---

## 5. Acceptance tests

Run every test on **Windows 11** and on **Linux**, unless a test names one OS. Use `tools/keytest.html` in a browser for timing, and a plain text editor for character counts.

| ID | Covers | Procedure | Pass criteria |
|---|---|---|---|
| AT-01 | FR-01–FR-03 | Windows 11: Settings → Bluetooth & devices → Add device → Bluetooth → `DotaKeypad`. | Pairs with no passkey and shows as a keyboard. `LED_STATUS` stays on. |
| AT-02 | FR-01–FR-03 | Linux: `bluetoothctl` → `scan on`, `pair`, `trust`, `connect`. | Pairs and connects. Key presses reach a text editor. |
| AT-03 | FR-04, NFR-06 | Power-cycle the board while the host is on. | Reconnects within 10 s. The first press after reconnect works. |
| AT-04 | FR-20 | Switches OFF. Tap `BTN_1` 20 times, then `BTN_2` 20 times. | Exactly 20 × `1` and 20 × `2`. The firmware log shows every hold 25 ± 5 ms (D21). |
| AT-05 | FR-20, FR-31 | Switch 1 OFF. Hold `BTN_1` for 2 s, then release. Repeat 5 times. | Exactly 5 × `1`, no autorepeat (D21). In the firmware log each press gives one key-down at the confirmed press and one key-up 25 ± 5 ms later, and nothing at the release. |
| AT-06 | FR-30–FR-32, NFR-02 | Switch 1 ON. Press `BTN_1` 50 times, at least 1 s apart. | Exactly 100 × `1`, and the intervals vary (not constant). Guidance (D15, D18, D20): in keytest, intervals in [60, 115] ms, min < 85 ms, max > 90 ms, standard deviation > 5 ms, hold durations 25 ± 15 ms; occasional outliers are allowed. On Windows the host-side guidance does not apply (KL1). Binding: the firmware log shows every gap in [75, 100] ms and every hold 25 ± 5 ms. |
| AT-07 | FR-33 | Switch 1 ON. Hold `BTN_1` for 3 s. | Exactly `11`, no autorepeat. |
| AT-08 | FR-34 | Switch 1 ON. Press `BTN_1` twice in quick succession, so that the serial log shows the second press while the sequence is still running (the sequence ends 100–125 ms after the first press is confirmed, D20; this may take several tries). | For that pair of presses, exactly `11`. |
| AT-09 | FR-11 | Switch 2 OFF, switch 1 ON. Press `BTN_1` and `BTN_2` at about the same time (within ~50 ms), then release both. Repeat 10 times. | Exactly 20 × `1` and 10 × `2`, in any order. The firmware log shows at least one round where key 2's tap falls inside key 1's double tap (D21). No key stays down. |
| AT-10 | FR-21, FR-41 | Switch 1 OFF. Press and hold `BTN_1`, turn switch 1 ON, keep holding for 2 s, release, then press `BTN_1` once more. | Exactly `111`: the held press gave one `1` and no double tap, the next press gave `11` (D21). `LED_DOUBLE_1` turns on with the switch. |
| AT-11 | FR-35 | Switch 1 ON. Press and hold `BTN_1`, turn switch 1 OFF within 100 ms, keep holding for 2 s. | Exactly `11`, no autorepeat. |
| AT-12 | FR-40–FR-42, FR-06 | Host Bluetooth off. Toggle both switches several times. Reset the board with each switch in each position. | LEDs follow the switches within 50 ms in every case. No crash. |
| AT-13 | FR-07, FR-36 | Switch 1 OFF. Hold `BTN_1`, turn host Bluetooth off, release, turn Bluetooth on, wait for reconnect, then press `BTN_1` and `BTN_2`. | One `1` from the held press and nothing else before the reconnect (D21). No stuck key. Typing works normally after the reconnect. |
| AT-14 | FR-51, FR-52 | Switches OFF. 100 quick taps on `BTN_1`. | Exactly 100 × `1`. |
| AT-15 | NFR-04, FR-09 | Switch 1 ON. Leave the keyboard idle for 30 s, then press `BTN_1` once. Repeat 10 times. Watch the serial log. | Each press gives exactly `11`. Each interval in [60, 115] ms (NFR-02, D20; guidance on Windows, KL1). The log shows no connection parameter change during idle, and latency stays 0. |
| AT-16 | FR-08, FR-43 | Hold both buttons while plugging in the board, for 3 s, then release. | `LED_STATUS` switches to the fast blink at 3 s. No `1` or `2` is typed. The previously paired host can no longer connect until it pairs again; after pairing the LED is steady on. |
| AT-17 | FR-05 | Board 5 m from the host with one interior wall between them. 100 presses in double-tap mode. | Exactly 200 characters, no disconnects. |
| AT-18 | NFR-05 | Keep connected for 8 h, run AT-04 and AT-06 at the start and the end. | No reset (uptime in the log). Both tests pass. |
| AT-19 | FR-60 | Read the serial log during AT-01 to AT-06. | Boot banner and every BLE, key and switch event are logged with timestamps. |
| AT-20 | FR-43 | Start with no bonds; pair; turn host Bluetooth off; turn it on again. Hold both buttons at power-up for 1 s only, then release. | Fast blink before pairing; steady on after pairing; slow blink while the host is off; steady on after reconnect. The 1 s hold starts the device normally with its bond kept. `LED_BOARD` mirrors `LED_STATUS` throughout. |
| AT-21 | NFR-12, FR-09 | Read the serial log at boot and after connecting on Windows 11 and on Linux. Leave the keyboard idle for 5 min. | CPU frequency 240 MHz. Latency 0 for the whole run. The interval logged is the one the host granted (7.5 ms if the host accepts the request); it does not grow during idle. No sleep is logged. |
| AT-22 | FR-37, FR-34, FR-30 | Linux. Switch 1 ON. Press `BTN_1` as fast as possible, repeatedly, for 20 s, while capturing the serial log. Count the characters. | The number of characters is even and equals 2 × the number of sequences in the log. In the log, for every two consecutive sequences of key 1, the time from tap 2's key-up to the next tap 1's key-down is at least 50 ms (−0/+5 ms). Every gap and hold meets NFR-02. |
| AT-23 | FR-20, FR-22, FR-37 | Linux. Switch 1 OFF. Press `BTN_1` as fast as possible, repeatedly, for 20 s, while capturing the serial log. Count the characters. | The number of characters equals the number of single taps in the log. In the log every hold is 25 ± 5 ms, and the time from one tap's key-up to the next tap's key-down of key 1 is at least 50 ms (−0/+5 ms) (D21). |

---

## 6. Out of scope

- Battery power, battery level reporting, sleep modes and any power optimisation. These are not just left out: they are forbidden (NFR-12).
- Wi-Fi, OTA updates, configuration through an app or a web page.
- Changing keys or timings at runtime.
- Connections to several hosts at the same time.
- Testing on macOS, iOS and Android. They may work, but they are not tested.
- Bluetooth Classic HID.
- Numeric keypad keys. Keyboard layouts where the top-row keys do not type `1` and `2` (for example French AZERTY, where they type `&` and `é`).

---

## 7. Technical constraints (input for `/speckit-plan`)

### 7.1 Toolchain

- PlatformIO through the **pioarduino** platform, which provides Arduino-ESP32 3.x. The official `platform = espressif32` provides only Arduino-ESP32 2.x and MUST NOT be used.
- Pinned platform:

  ```ini
  platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.313/platform-espressif32.zip
  ; = Arduino-ESP32 3.3.13, ESP-IDF 5.5.6
  ```

  55.03.39 (Arduino-ESP32 3.3.9) MUST NOT be used: its SCons 4.8.1 pin conflicts with PlatformIO Core 6.2.0 in the `custom_sdkconfig` build that removes modem sleep (D16).

- `board = esp32dev`, `framework = arduino`, `monitor_speed = 115200`.
- `upload_speed = 460800`: the CH340 USB-UART bridge is unreliable on macOS at the default 921600 baud.
- Development host: macOS (Apple Silicon or Intel), zsh. Build, upload and test commands MUST work there. The serial port is `/dev/cu.usbserial-*` (Apple driver) or `/dev/cu.wchusbserial*` (WCH driver); do not hard-code a port in `platformio.ini`.
- Native unit tests are compiled with the Apple clang from Xcode Command Line Tools.
- Acceptance tests (section 5) run on Windows and Linux hosts. The Mac MAY be paired for quick checks during development, but it is not an acceptance host.

### 7.2 Libraries

- **HijelHID_BLEKeyboard** 0.5.0 or newer: <https://github.com/HijelHub/HijelHID_BLEKeyboard>.
  - Its author tested it with Arduino-ESP32 3.3.7 and NimBLE-Arduino 2.5.0. It requires NimBLE-Arduino 2.3.8 or newer.
  - Its README lists every ESP32 chip with BLE except ESP32-S2 and ESP32-P4 as supported. The classic ESP32 is not named explicitly.
- **NimBLE-Arduino** 2.5.x (latest release: 2.5.1): <https://github.com/h2zero/NimBLE-Arduino>.
- Pin exact versions in `lib_deps`. Use the PlatformIO registry if it resolves under pioarduino. Otherwise use Git URLs pinned to a release tag or commit.

### 7.3 HijelHID_BLEKeyboard API facts (from its README)

- Header `HijelHID_BLEKeyboard.h`, class `HijelHID_BLEKeyboard`, constructor `(deviceName, manufacturer, batteryLevel)`.
- `setSecurityMode(HIDSecurity::JustWorks)` is called before `begin()`. Just Works is the default.
- `setTxPower(level)`: level 1 = −12 dBm … 8 = +9 dBm. The default is 8. Set it explicitly anyway (FR-05).
- `press(key)`, `release(key)`, `releaseAll()`. `tap()` has built-in delays: do not use it in the non-blocking sequencer.
- `setConnIntervalMs(ms)`: sets the requested active connection interval, 7.5–1000 ms, default 7.5 ms. Call before `begin()`. There is no public API for latency or supervision timeout.
- `isPaired()` becomes true only after authentication. Use it as the "ready to send" signal. `isConnected()` can be true before encryption completes, and the first report can then be lost.
- `clearBonds()`, `isBonded()`.
- Key constants `KEY_1` and `KEY_2` (`src/BLEHIDKeys.h`).
- Idle radio power saving (from the library header): after `HID_IDLE_THRESHOLD_MS` = 5000 ms without key events, the library asks the host for slave latency up to `HID_IDLE_LATENCY` = 4 and an interval of at least 15 ms. On the next key press it asks for the active parameters again (7.5 ms, latency 0, 3000 ms timeout) and retries up to 3 times. The host can take several seconds to apply them. There is no public API to turn this off, and the header says these defines cannot be overridden from a sketch. NFR-04 requires removing this behaviour. `getIdleTime()` is read-only.
- `beforeSleep()`, `afterWake()`, `setAfterWakeTimeout()`, `setAfterWakeSettle()`: sleep support, MUST NOT be used (NFR-12).
- On Windows, the HID descriptor is cached. After a change to the descriptor or the name, remove the device in Windows and pair it again.

### 7.4 First task: library spike

Before the main implementation, build a minimal sketch with HijelHID_BLEKeyboard on this board. Check that it pairs with Windows and Linux and types `1`. Also check the power items: read back the CPU frequency, check modem sleep in the framework `sdkconfig`, and log the connection parameters each host grants with and without the idle power saving patch (NFR-04, NFR-12). If it fails, the fallback order is:

1. Build the HID keyboard directly on NimBLE-Arduino 2.x (`NimBLEHIDDevice`). Set TX power with `NimBLEDevice::setPower(9)` (dBm). Request the FR-09 parameters with `NimBLEServer::updateConnParams(handle, 6, 6, 0, 300)` after each connection.
2. Use T-vK/ESP32-BLE-Keyboard with a fix for Arduino-ESP32 3.x. Set TX power with `esp_ble_tx_power_set(..., ESP_PWR_LVL_P9)` for DEFAULT, ADV and each connection handle, after the connection is up.

Record the result in the plan.

### 7.5 Suggested structure

```text
platformio.ini            envs: esp32dev, native
include/config.h          pins, timings, names, TX power, log level
lib/keypad_core/          plain C++, no Arduino.h
    debouncer.*           FR-50..FR-52
    key_channel.*         single/double-tap state machine, FR-20..FR-36
    led_logic.*           FR-41..FR-43
    boot_gesture.*        FR-08
    interfaces.h          Clock, Random, HidSink (keyDown, keyUp, releaseAll)
lib/HijelHID_BLEKeyboard/ only if the fork is vendored instead of pinned by Git URL (NFR-04)
src/main.cpp              setup/loop, pin I/O, wiring of modules
src/ble_hid_sink.*        HidSink over HijelHID; drops events while !isPaired()
src/log.*                 non-blocking serial log, FR-60
test/test_keypad_core/    Unity tests (env:native)
tools/keytest.html        FR-61
```

- Call the HID library from one task only.
- `[env:native]`: `platform = native`, `test_framework = unity`, and only `lib/keypad_core` is compiled.
- Build flags for project code: `-Wall -Wextra`. The log level is a build flag.

---

## 8. Decisions and open questions

### 8.1 Decisions (2026-12-02)

| ID | Decision |
|---|---|
| D1 | Power from USB-C only. No battery. All power saving is off: full CPU speed, no sleep, no modem sleep, no idle link slowdown, maximum TX power (NFR-12). |
| D2 | Single mode mirrors the physical button (press and release); superseded by D21: single mode sends one tap at the press, like a pedal. Double-tap mode starts on press and ignores the release. |
| D3 | A new press of the same button during its sequence is ignored, not queued. |
| D4 | The double-tap interval is measured from key-down to key-down. Each tap is held for 40 ms (25 ms since D18). |
| D5 | BLE TX power is set to the maximum, +9 dBm. |
| D6 | Top-row digit keys, not keypad keys. |
| D7 | Hosts: Windows and Linux. |
| D8 | Mode LEDs are active HIGH, with a series resistor to GND. |
| D9 | Main library: HijelHID_BLEKeyboard on NimBLE-Arduino 2.x, with Arduino-ESP32 3.x through pioarduino. |
| D10 | Firmware is developed on macOS (VS Code, pioarduino IDE, Claude Code, Spec Kit with the default `sh` scripts). |
| D11 | Device name: `DotaKeypad`. |
| D12 | Bluetooth status LED is an external LED on GPIO21: fast blink in pairing mode, slow blink while waiting for a bonded host, steady on when connected. The on-board LED mirrors it. |
| D13 | Pairing reset: both buttons held for 3 s at power-up clear all bonds and enter pairing mode. |
| D14 | HijelHID_BLEKeyboard's idle power saving is removed, by a pinned fork or by the NimBLE fallback (NFR-04). The BLE link always requests 7.5 ms, latency 0 (FR-09). |
| D16 | (2026-12-04) The pinned platform is pioarduino **55.03.313** (Arduino-ESP32 3.3.13, ESP-IDF 5.5.6), replacing 55.03.39. 55.03.39 pins SCons 4.8.1, which conflicts with PlatformIO Core 6.2.0 (SCons 4.11.1) during the `custom_sdkconfig` hybrid compile that removes Bluetooth modem sleep (NFR-12): the build fails with `ModuleNotFoundError: SCons.Tool.FortranCommon`. 55.03.313 pins SCons 4.11.1, is the newest Arduino 3.3 release and meets HijelHID's "Arduino Core ≥ 3.3.7". The 61.x line (Arduino 4.0 / ESP-IDF 6.1) is not used while HijelHID 0.6.0 does not support it. Evidence: plan research R3, spike S3. Constitution amended to v1.0.1 in the same change. |
| D15 | (2026-12-03, after AT-06 on Windows) The purpose of the random double-tap gap is to avoid a constant delay, not to hit an exact distribution on the host. The device-side limits of NFR-02 stay binding: gap uniformly random in [`DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS`] (FR-32; [200, 400] ms when D15 was made, [100, 250] ms since D17, [50, 100] ms since D18, [75, 100] ms since D20) and hold `TAP_HOLD_MS` (40 ms when D15 was made, 25 ms since D18), within ±5 ms in the firmware log. The host-side numbers (the NFR-02 window, min/max/standard deviation, hold `TAP_HOLD_MS` ± 15 ms) are guidance: occasional outliers caused by the radio link or the host's input timestamps do not fail NFR-02 or AT-06, as long as every press gives exactly two characters and the intervals visibly vary. |
| D17 | (2026-12-04) The double-tap gap (FR-32) is narrowed from [200, 400] ms to **[100, 250] ms**, so a double tap comes faster. The tap hold stays 40 ms, so the key is up for at least 60 ms between the two taps, and `TAP_HOLD_MS < DOUBLE_GAP_MIN_MS` still holds. The host window of NFR-02 follows the same ±15 ms margin: [85, 265] ms. AT-06's guidance becomes min < 140 ms and max > 210 ms (the lower and upper quarter of the range, as before); the standard-deviation guidance (> 30 ms) stays, since a uniform gap over [100, 250] has a standard deviation of about 44 ms. AT-06 results recorded before D17 do not count and AT-06 is re-run. |
| D18 | (2026-12-04) The double-tap gap (FR-32) is narrowed from [100, 250] ms to **[50, 100] ms**, so a double tap comes faster still. The tap hold (FR-31) is shortened from 40 ms to **25 ms** (superseding the 40 ms in D4), so the key is up for at least 25 ms between the two taps; with a 40 ms hold it would be up for only 10 ms, which a host or game that samples key state once per frame (~16.7 ms at 60 fps) can miss. `TAP_HOLD_MS < DOUBLE_GAP_MIN_MS` still holds. The host window of NFR-02 keeps the ±15 ms margin: [35, 115] ms. AT-06's guidance becomes min < 65 ms and max > 85 ms (the lower and upper quarter of the range, rounded outward as in D17) and hold 25 ± 15 ms; the standard-deviation guidance becomes > 10 ms, since a uniform gap over [50, 100] has a standard deviation of about 14.7 ms. AT-08 is reworded because a second press 150 ms after the first now falls after the sequence. AT-11 is kept as written: since the sequence ends 75–125 ms after the confirmed press, the switch often turns OFF after the sequence has ended, so on hardware AT-11 checks that a press started in double-tap mode and held past the switch change gives exactly `11` with no autorepeat (FR-35, second sentence); turning the switch OFF while the sequence runs (FR-35, first sentence) is covered by the unit tests (NFR-08). Linux is the primary host for now; the Windows first-report delay after idle is accepted as known limitation KL1 (§8.3). AT-06 and AT-15 results recorded before D18 do not count and are re-run (AT-06 on Linux; the Windows run checks only the character count). |
| D19 | (2026-12-04) When `BTN_1` is pressed very quickly and repeatedly in double-tap mode on Linux, the host can see an odd number of characters. A press confirmed within a few ms after tap 2's key-up of the previous sequence started the next sequence at once, so the host saw a key-up followed by a key-down of the same key 0–8 ms later; at a 7.5 ms connection interval both usually arrive together. Applications that read key state once per frame, or that treat a release immediately followed by a press of the same key as autorepeat (a common X11 heuristic), then merge two taps into one. The device sent the right number of events; the host-side merge is the cause. Inside a sequence the key is already up for at least 25 ms (D18), and in single mode the debounce keeps it up for at least 25 ms, so only the time between sequences needed a minimum. **Decision**: new FR-37, a minimum key-up of `DOUBLE_REPEAT_GAP_MS` = **50 ms** between sequences of the same button (user choice; acceptable for the use case). An early press is deferred, not dropped, so every press still gives exactly two taps; the deferral is at most 50 ms and happens only when presses come faster than one sequence plus 50 ms. FR-34 and FR-36 cover the deferred state, NFR-01 gets the matching exception, and AT-22 checks the behaviour on hardware. |
| D20 | (2026-12-04, after a Linux test with the D19 build) A double tap on `BTN_2`, pressed at a normal pace (about 1 s apart), gave one character instead of two. The serial log shows that sequence complete and on time: down, up after 25 ms, down after a 55 ms gap, up after 25 ms, each handed to the BLE stack within 1 ms; all 44 sequences of the run were complete, with no warning, drop or disconnect. The failing sequence had the second-shortest key-up between its taps (30 ms; the run's range was 26–73 ms). A host application that samples key state at intervals can miss a release that short, especially after BLE delivery shifts each event by up to a connection interval (7.5 ms), and then sees the key held through both taps. **Decision** (user choice): FR-32's gap is narrowed from [50, 100] ms to **[75, 100] ms**, so with the 25 ms hold (FR-31, unchanged) the key is up for at least **50 ms** between the two taps, the same minimum as between sequences (FR-37, D19). The NFR-02 host window keeps the ±15 ms margin: [60, 115] ms. AT-06's guidance becomes min < 85 ms and max > 90 ms (the lower and upper quarter of the range, rounded outward as in D17) and standard deviation > 5 ms, since a uniform gap over [75, 100] has a standard deviation of about 7.5 ms. A sequence now ends 100–125 ms after the confirmed press (AT-08). AT-06, AT-08, AT-15 and AT-22 results recorded before D20 do not count. |
| D21 | (2026-12-05) New requirement from the user: single mode works like a **pedal**. A press sends one tap (key-down, `TAP_HOLD_MS` = 25 ms hold, key-up) at the confirmed press edge, instead of mirroring the button; holding or releasing the button changes nothing, so there is no host autorepeat. The timings are the same as in double-tap mode (user choice): the same 25 ms hold (FR-31) and the same minimum key-up of `DOUBLE_REPEAT_GAP_MS` = 50 ms between two sequences of the same button (FR-37), which now applies to single taps too and across mode changes; an early press is deferred, not dropped. A single tap is a sequence of one tap (new FR-22), so the same-button rule (FR-34), link-loss cancel (FR-36) and deferral (FR-37) apply to it. FR-20 and FR-21 are rewritten: the mode is read at the press edge, and a switch change during a single tap lets it finish (the old "switch ON while held sends key-up at once" case cannot happen any more, since the key is never held). `DOUBLE_REPEAT_GAP_MS` keeps its name to avoid churn. AT-05, AT-09, AT-10 and AT-13 are reworded (they relied on host autorepeat while held), AT-04 gets a device-log hold check, and new AT-23 checks fast single taps on Linux. Results of AT-04, AT-05, AT-09, AT-10, AT-13 and AT-14 recorded before D21 do not count. Risk: the open lost-tap issue OI-001 has a leading hypothesis that the 25 ms hold is too short after radio jitter; if that is confirmed, `TAP_HOLD_MS` changes for both modes. |

### 8.3 Known limitations

| ID | Limitation |
|---|---|
| KL1 | (2026-12-04, D18) On Windows 11, after about 2 s without traffic, the first report of a press reaches the host 60–80 ms late: tap 1's key-down and key-up arrive together, so with a gap of 100 ms or less (D18, D20) they arrive at about the same time as tap 2. The firmware log shows correct timing, and Linux is not affected (research R9), so the cause is on the Windows side. Every press still gives exactly two characters in order, but the host-side timing (NFR-02 window, AT-06 guidance, AT-15 interval) does not hold on Windows, and an application that samples key state once per frame may see a single press. Accepted while the keypad is used on Linux. |

### 8.2 Open questions (defaults apply until answered)

| ID | Question | Default |
|---|---|---|
| Q4 | Required range? | 5 m through one interior wall (AT-17) |

---

## 9. References

- HijelHID_BLEKeyboard README: <https://github.com/HijelHub/HijelHID_BLEKeyboard>
- NimBLE-Arduino releases: <https://github.com/h2zero/NimBLE-Arduino/releases>
- pioarduino platform versions: <https://github.com/sivar2311/platform-espressif32-versions>
- ESP32 BLE TX power configuration: <https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/advanced-development/performance/modify-tx-power.html>
- Spec Kit command reference: <https://github.github.io/spec-kit/reference/agentic-sdd.html>
