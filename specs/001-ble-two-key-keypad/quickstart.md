# Quickstart: build, test and validate the BLE Two-Key Keypad

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

## 1. Prerequisites (macOS development host)

- PlatformIO Core 6.2.x (`~/.platformio/penv/bin/pio`), or the pioarduino IDE extension in
  VS Code.
- Xcode Command Line Tools (`xcode-select --install`). These provide Apple clang for the
  native tests.
- USB-UART driver: the Apple built-in driver (`/dev/cu.usbserial-*`) or WCH
  (`/dev/cu.wchusbserial*`).
- Hardware wired as in requirements §2.3 (buttons and switches to GND; LEDs through
  330 Ω–1 kΩ to GND).
- Acceptance hosts: one Windows 11 PC, one Linux PC with BlueZ.

## 2. Build and unit tests (merge gates, NFR-09)

```sh
pio test -e native                 # keypad_core Unity tests (FR-08, 11, 20–36, 41, 43, 51–52)
pio run  -e esp32dev               # firmware; 0 warnings in src/ and lib/keypad_core
```

The first `esp32dev` build rebuilds the Arduino libraries because of `custom_sdkconfig`
(modem sleep off, research R4). It takes several minutes and needs network access. Later
builds are incremental.

## 3. Flash and watch the log

```sh
pio run -e esp32dev -t upload      # auto-detects /dev/cu.usbserial-* or /dev/cu.wchusbserial*
pio device monitor -b 115200
```

Expected boot lines (format: [contracts/serial-log.md](contracts/serial-log.md)):

```text
I BOOT fw=0.1.0 chip=ESP32-D0WD-V3 rev=3 cpu=240MHz mac=…
I BOOT tx adv=P9 scan=P9 default=P9
I BOOT modem_sleep=off (…)
I BLE advertising bonds=0
```

Status LED: fast blink (no bond yet). Mode LEDs follow the switches.

## 4. Acceptance run (Windows 11 and Linux)

Open `tools/keytest.html` in a browser on the host for every timing test and keep the serial
monitor open. Full procedures and pass criteria: requirements §5. Order and grouping:

| Group | Tests | Spec story |
|---|---|---|
| Pairing and single mode | AT-01 (Win), AT-02 (Linux), AT-04, AT-05, AT-14, AT-23 (Linux) | US1 |
| Double tap and LEDs | AT-06, AT-07, AT-08, AT-09, AT-10, AT-11, AT-12, AT-22 | US2 |
| Link robustness | AT-03, AT-13, AT-15, AT-21, AT-17 | US3 |
| Status LED and reset | AT-20, AT-16 | US4 |
| Diagnostics | AT-19 (read the log from the runs above) | US5 |
| Soak | AT-18 (8 h) | US3 |

Key evidence:
- **AT-04 / AT-05 / AT-23** (D21, single mode): each press gives one `KEY n down mode=single`
  line and one `KEY n up mode=single` line 25 ± 5 ms later, and nothing at the release, even
  after a 2 s hold (no autorepeat on the host). AT-23 (Linux): after 20 s of fast presses the
  character count equals the number of single taps in the log, and each `KEY 1 down` is
  ≥ 50 ms after the previous `KEY 1 up`.
- **AT-06** (D18, D20): binding, the serial log shows every gap in [75, 100] ms and every hold
  25 ± 5 ms. On Linux the keytest statistics for key `1` show 50 intervals in [60, 115],
  min < 85, max > 90, σ > 5, and holds 25 ± 15 ms (occasional outliers allowed, D15). On
  Windows only the character count is checked on the host (KL1).
- **AT-08** (D18): the second press counts only if the serial log shows it while the sequence
  is still running (100–125 ms after the first confirmed press, D20); that pair gives exactly `11`.
- **AT-22** (D19, Linux): count the characters after 20 s of fast presses and compare with the
  log: characters = 2 × sequences (an even number). For each pair of consecutive key-1
  sequences, the next `KEY 1 down … tap=1` line is ≥ 50 ms after the previous `KEY 1 up … tap=2`
  line. If the count is odd while the log is even, the cause is outside the state machine
  (research R13, remaining risk).
- **AT-15 / AT-21**: the log shows `CONN … latency=0` once after connect and **no further
  `CONN` line** during idle periods. `cpu=240MHz` at boot.
- **AT-16**: `GEST bonds_cleared` at about 3000 ms and fast blink. The old host fails to
  reconnect until it is paired again.

## 5. Static compliance checks (run before every merge)

```sh
# NFR-12: no power-saving APIs anywhere in project code
! grep -rnE 'esp_pm_configure|esp_light_sleep_start|esp_deep_sleep_start|beforeSleep|afterWake|setAfterWake' src lib/keypad_core include
# NFR-03 / R1: no blocking calls in the core or input path
! grep -rnE '\bdelay\(|\.tap\(|\.print\(' lib/keypad_core src/input_task.cpp
# Constitution II: core is hardware-free
! grep -rnE '#include *<(Arduino|freertos|esp_|NimBLE)' lib/keypad_core
# NFR-11: no Wi-Fi
! grep -rn 'WiFi' src include
# NFR-12 / Constitution IV: modem sleep compiled out (path recorded by spike step S3)
grep -q '# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set' <generated sdkconfig>
# Principle I: every requirement ID in spec.md appears in code, tests, tools or platformio.ini
```

`tools/check.sh` runs all of these.

## 6. Spike (first task, requirements §7.4)

Follow research.md "Spike plan" S1–S4 and S6a and record the results there before main
implementation starts, then record the library decision in plan.md. S5 and S6b run later,
during US2 and US3.
