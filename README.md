# DotaKeypad

A two-key Bluetooth Low Energy keyboard built on an ESP32. Button 1 types `1`, button 2 types `2`.
With its toggle switch OFF, a button works like a pedal: one press sends one tap of its key, however
long you hold it. With the switch ON, the button is in **double-tap mode**: one press sends two
taps of the key, with a random 75–100 ms pause between them.

The device pairs with Windows 10/11 and Linux as a standard BLE keyboard, with no drivers. It is
powered over USB-C and runs at full speed all the time: no sleep and no power saving of any kind.

## Capabilities

- **Two keys**: the top-row digit keys `1` and `2` (HID usages 0x1E and 0x1F, no modifiers). They
  work independently, so you can press one while the other is still sending its taps.
- **Single mode** (switch OFF), like a pedal: pressing the button sends one tap at once. The key
  goes down when the press is confirmed and up 25 ms later, without waiting for you to release the
  button. Holding or releasing the button changes nothing, so there is no autorepeat: holding it
  for 10 seconds still types one `1`. Two taps of the same button are at least 50 ms apart (see
  below); if you press again sooner, the press isn't lost, its tap just waits.
- **Double-tap mode** (switch ON): pressing the button sends tap 1, a random pause, then tap 2,
  without waiting for you to release it.
  - Each tap holds the key for 25 ms, and the key is up for at least 50 ms between the two taps.
  - The time from tap 1's key-down to tap 2's key-down is a random whole number of milliseconds
    from 75 to 100, drawn from the ESP32 hardware random number generator for every press.
  - Holding the button does not repeat. Pressing the same button again while its two taps are still
    running is ignored.
  - Two taps or double taps of the same button, in either mode, are always at least 50 ms apart:
    from the last key-up of one to the first key-down of the next. If you press again sooner, the
    press isn't lost; its double tap starts as soon as the 50 ms have passed. The same rule
    applies to single taps. Without this, a key-up and the next key-down could reach the
    computer together, and some programs (games that read the keyboard once per frame, or that
    treat a quick release and press as autorepeat) would merge two taps into one.
- **Mode LEDs**: one LED per key, lit while that key's switch is in double-tap mode. They work
  whether or not a computer is connected.
- **Bluetooth status LED**:

  | Pattern | Meaning |
  |---|---|
  | Fast blink (4 Hz) | Pairing mode: no computer is paired yet |
  | Slow blink (1 Hz) | Waiting for the paired computer to connect |
  | Steady on | Connected and ready to type |

  The blue LED on the board shows the same pattern.
- **Fast, steady link**: the device asks the computer for a 7.5 ms connection interval with zero
  latency, sends at the maximum radio power (+9 dBm), and never slows the link down when idle.
- **Safe disconnects**: if the link drops, every key is released and any double tap in progress is
  cancelled, so no key is stuck when the computer reconnects. Key presses made while nothing is
  connected are dropped, not saved for later.
- **Automatic reconnect**: pairing is stored in flash memory, so a paired computer reconnects on its
  own after the board restarts (within about 3 s in testing).
- **Pairing reset**: hold both buttons while powering on, for 3 seconds, to forget all paired
  computers (see [Pairing](#pairing)).
- **Serial log** at 115200 baud: boot information, Bluetooth events, link settings and every key
  and switch event with a millisecond timestamp.
- **Timing test page**: [tools/keytest.html](tools/keytest.html) measures key timing on the
  computer side in a browser.

## Hardware

### Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32 dev board with an **ESP-WROOM-32** module and USB-C | Classic ESP32, PlatformIO board `esp32dev`. A CH340 or CP2102 USB-serial chip on the board is used for flashing and logs. |
| 2 | Momentary push button | The keys `1` and `2` |
| 2 | SPST toggle switch | Double-tap mode, one per key |
| 3 | LED | Two mode LEDs and one Bluetooth status LED |
| 3 | Resistor, 330 Ω to 1 kΩ | One in series with each LED (keeps each pin at or under 10 mA) |
| 1 | USB-C cable and 5 V supply | Charger, power bank or computer USB port |

### Wiring

Buttons and switches connect between the GPIO pin and GND; the firmware enables the internal
pull-up, so no external resistors are needed. LEDs connect from the GPIO pin through the resistor
to the LED's anode, with the cathode to GND.

| Signal | GPIO | Connect to | Behaviour |
|---|---|---|---|
| Button 1 | 32 | Push button to GND | Pressed = types `1` |
| Button 2 | 33 | Push button to GND | Pressed = types `2` |
| Switch 1 | 25 | Toggle switch to GND | Closed = double-tap mode for `1` |
| Switch 2 | 26 | Toggle switch to GND | Closed = double-tap mode for `2` |
| Mode LED 1 | 18 | Resistor → LED → GND | On = double-tap mode for `1` |
| Mode LED 2 | 19 | Resistor → LED → GND | On = double-tap mode for `2` |
| Status LED | 21 | Resistor → LED → GND | Bluetooth status (table above) |
| Board LED | 2 | Already on the board | Copies the status LED |

```text
GPIO 32 ──[button]── GND        GPIO 18 ──[330 Ω]──►|── GND   (mode LED 1)
GPIO 33 ──[button]── GND        GPIO 19 ──[330 Ω]──►|── GND   (mode LED 2)
GPIO 25 ──[switch]── GND        GPIO 21 ──[330 Ω]──►|── GND   (status LED)
GPIO 26 ──[switch]── GND
```

If you move a signal to another pin, change it in [include/config.h](include/config.h). Avoid these
pins, which the build rejects:

- GPIO 0, 5, 12 and 15: strapping pins (GPIO 12 pulled high at reset stops the board booting).
- GPIO 6–11: wired to the flash chip.
- GPIO 1 and 3: the serial port used for flashing and logs.
- GPIO 34–39 for buttons or switches: these pins have no internal pull-up.

### Power

5 V through the board's USB-C connector. There is no battery. The board draws about 80–130 mA all
the time, which keeps most power banks awake; if a power bank still switches itself off, use a
different one or a charger.

## Build and upload

### Prerequisites

The project has been developed and tested on macOS. PlatformIO also runs on Windows and Linux, but
those have not been tried as build machines.

- **PlatformIO Core 6.2.x**, either the command-line tool or the pioarduino IDE extension for
  VS Code. If the `pio` command is not found after installing, use the full path
  `~/.platformio/penv/bin/pio`.
- **Xcode Command Line Tools** (`xcode-select --install`), only for running the unit tests on the
  Mac.
- A **USB data cable** (some USB-C cables only carry power). On macOS the board appears as
  `/dev/cu.usbserial-*` (Apple's built-in driver) or `/dev/cu.wchusbserial*` (WCH driver for the
  CH340 chip).

You don't need to install anything else: PlatformIO downloads the pinned ESP32 platform
(pioarduino 55.03.313 = Arduino-ESP32 3.3.13) and NimBLE-Arduino 2.5.2 on the first build. The
Bluetooth keyboard library (HijelHID_BLEKeyboard 0.6.0) is included in the repository with a few
patches; see [Project layout](#project-layout).

### 1. Build the firmware

```sh
pio run -e esp32dev
```

The first build takes several minutes and needs an internet connection: it rebuilds the ESP32
framework with Bluetooth modem sleep turned off. Later builds are quick. Project code is built with
`-Wall -Wextra -Werror`, so any compiler warning fails the build.

### 2. Upload to the board

Connect the board over USB-C, then:

```sh
pio run -e esp32dev -t upload
```

PlatformIO finds the serial port by itself; `platformio.ini` doesn't name one. If it picks the
wrong port, add `--upload-port /dev/cu.usbserial-XXXX`. Upload runs at 460800 baud because the
CH340 chip is unreliable on macOS at the default 921600.

If the upload can't connect ("Failed to connect to ESP32"), hold the board's **BOOT** button while
the upload starts, and release it once writing begins.

### 3. Watch the serial log

```sh
pio device monitor -b 115200
```

After a reset you should see lines like:

```text
[        3] I BOOT fw=0.1.0 chip=ESP32-D0WD-V3 rev=3.1 cpu=240MHz mac=…
[       41] I BOOT tx adv=P9 scan=P9 default=P9
[       41] I BOOT modem_sleep=off (…)
[       45] I BLE advertising bonds=0
```

Each line is `[milliseconds] level tag message`. Tags: `BOOT`, `BLE` (advertising, connected,
authenticated, disconnected), `CONN` (link settings), `KEY` (every key down and up, with the mode),
`SW` (switch changes), `GEST` (pairing reset) and `SYS`. To change how much is logged, edit
`-DLOG_LEVEL=2` in [platformio.ini](platformio.ini): 0 = errors only, 1 = warnings, 2 = info
(default), 3 = debug.

Only one program can use the serial port at a time. If the log is garbled or the upload reports
the port is busy, close any other program holding it, such as another serial monitor or a
3D-printer slicer like UltiMaker Cura (`lsof /dev/cu.usbserial-*` shows which program it is).

### 4. Run the checks (optional)

```sh
pio test -e native     # unit tests for the key, switch and LED logic, run on your computer
tools/check.sh         # static checks: no sleep or Wi-Fi code, no blocking calls in the key path
```

`tools/check.sh` reads the framework configuration generated by the ESP32 build, so run
`pio run -e esp32dev` first.

## Pairing

### First pairing

A freshly flashed board starts in pairing mode (status LED blinking fast).

- **Windows 10/11**: Settings → Bluetooth & devices → Add device → Bluetooth → **DotaKeypad**. No
  PIN is asked.
- **Linux (BlueZ)**: in `bluetoothctl`, run `scan on`, then `pair <address>`, `trust <address>`
  and `connect <address>`.

When the status LED stays on, the keyboard is ready.

### Pairing with a different computer (pairing reset)

1. Unplug the board.
2. Hold **both** buttons and plug it back in (or press **EN** to reset it while holding them).
3. Keep holding for 3 seconds, until the status LED starts blinking fast.
4. Release the buttons. All stored pairings are now erased; pair the new computer as above.

Releasing either button before 3 seconds starts the board normally and keeps its pairing. No `1`
or `2` is typed for buttons that were held during startup.

The computer that was paired before won't connect any more; on that computer, remove
DotaKeypad and pair it again. Windows remembers a device's description, so also remove and re-pair
it on Windows after flashing firmware that changes the device name.

## Measuring timing

Open [tools/keytest.html](tools/keytest.html) in a browser on the paired computer. It's a single
file with no internet access needed, and works in current Chrome, Firefox, Edge and Safari. It
lists every key-down and key-up of `1` and `2` with timestamps, how long each key was held and the
time since the previous press of the same key, and shows the minimum, maximum, mean and standard
deviation of the double-tap intervals. Autorepeat events are marked and left out of the
statistics.

What the computer measures includes Bluetooth delays, so expect double-tap intervals of roughly
60–115 ms there (on Linux; on Windows see [Limitations](#limitations)). The serial log gives the device's own timings, which stay within ±5 ms of the
targets.

## Configuration

All settings are in [include/config.h](include/config.h). Change them there, then build and upload
again; nothing can be changed while the device is running.

| Setting | Default | Meaning |
|---|---|---|
| `PIN_*` | see [Wiring](#wiring) | GPIO for each button, switch and LED |
| `DEBOUNCE_MS` | 25 | An input must be stable this long before a change counts |
| `TAP_HOLD_MS` | 25 | How long each tap holds the key, in both modes |
| `DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS` | 75, 100 | Range of the random time from tap 1 to tap 2 (key-down to key-down) |
| `DOUBLE_REPEAT_GAP_MS` | 50 | Minimum time the key stays up between two taps or double taps of the same button, in either mode |
| `PAIRING_RESET_HOLD_MS` | 3000 | How long both buttons must be held at startup to erase pairings |
| `STATUS_FAST_HALF_MS`, `STATUS_SLOW_HALF_MS` | 125, 500 | Status LED blink timing |
| `DEVICE_NAME`, `MANUFACTURER` | `DotaKeypad`, `DIY` | Bluetooth name (at most 29 characters) and manufacturer |
| `TX_POWER_LEVEL` | +9 dBm | Radio transmit power |
| `CONN_INTERVAL_UNITS`, `CONN_LATENCY`, `CONN_TIMEOUT_UNITS` | 7.5 ms, 0, 3000 ms | Link settings requested from the computer |

The build checks the values: it fails if the tap hold is not shorter than the minimum gap, if the
name is too long, if a pin is used twice or if a pin from the avoid list is chosen.

## Project layout

```text
include/config.h              every pin, timing, name and radio setting
src/                          ESP32 firmware: startup, input task, Bluetooth output, radio, log
lib/keypad_core/              key, switch, LED and pairing-reset logic in plain C++ (no Arduino),
                              so it can be unit-tested on a computer
lib/HijelHID_BLEKeyboard/     Bluetooth keyboard library 0.6.0, included with patches
test/test_keypad_core/        Unity unit tests for lib/keypad_core (pio test -e native)
tools/keytest.html            timing test page
tools/check.sh                static checks
specs/001-ble-two-key-keypad/ specification, design notes, test results and logs
open-issues/                  known problems not solved yet, with evidence and next steps
requirements.md               full requirements (FR-*, NFR-*, AT-*)
```

The Bluetooth library is copied into the repository rather than downloaded because it needed
changes: as published, it slows the link after 5 s of inactivity, pauses up to 100 ms in the key
path and transmits at +6 dBm instead of +9 dBm. Each change is a patch in
`lib/HijelHID_BLEKeyboard/patches/`, described in
[lib/HijelHID_BLEKeyboard/UPSTREAM.md](lib/HijelHID_BLEKeyboard/UPSTREAM.md).

## Limitations

- Tested with Windows 11 and Linux only. macOS, iOS and Android may work but haven't been tested.
- One computer at a time.
- The keys send the top-row `1` and `2` key codes. On keyboard layouts where those keys type
  something else (for example French AZERTY, where they type `&` and `é`), you get those
  characters.
- On Windows, the first key report after about 2 seconds of inactivity can arrive at the computer
  about 70 ms late. In double-tap mode, tap 1's down and up then reach the computer together, and
  the interval measured on the computer is shorter than the one the device sent. With the 75–100 ms
  gap, tap 1 then arrives at about the same time as tap 2: both characters still arrive, in order,
  but the timing seen on Windows isn't meaningful, and a program that checks key state once per
  frame may see a single press. The device's own timing is correct and Linux doesn't show this, so
  the delay is on the Windows side; the cause isn't known yet. Linux is the primary host for now
  (known limitation KL1 in [requirements.md](requirements.md)).
- Open issues: see [open-issues/](open-issues/). In particular, in double-tap mode on Linux one tap
  is occasionally lost (about 1 in 50–100 presses), although the device sends both taps on time
  ([OI-001](open-issues/OI-001-lost-tap-in-double-tap-on-linux.md)).
- Testing status: see
  [specs/001-ble-two-key-keypad/acceptance-results.md](specs/001-ble-two-key-keypad/acceptance-results.md).
  Some acceptance tests (range, the 8-hour soak and most of the Linux round) haven't been run yet.

## License

The included HijelHID_BLEKeyboard library is licensed under Apache-2.0
([lib/HijelHID_BLEKeyboard/LICENSE](lib/HijelHID_BLEKeyboard/LICENSE)).
