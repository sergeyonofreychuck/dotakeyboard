# Feature Specification: BLE Two-Key Keypad

**Feature Branch**: `new_power`

**Created**: 2026-12-02

**Status**: Draft

**Input**: User description: "Build the firmware described in `requirements.md` v1.4 (BLE two-key
keypad: keys `1` and `2`, per-key double-tap mode with a random 200–400 ms gap, mode LEDs,
Bluetooth status LED, USB-powered with all power saving off)."

**Amended**: 2026-12-04 to `requirements.md` v1.6 (D17: double-tap gap narrowed to
100–250 ms; host window [85, 265] ms). Amended again 2026-12-04 to `requirements.md` v1.7
(D18: double-tap gap narrowed to 50–100 ms; tap hold 25 ms; host window [35, 115] ms; AT-08
reworded; known limitation KL1, Windows first-report delay after idle, with Linux the primary
host for now). Amended again 2026-12-04 to `requirements.md` v1.8 (D19: at least 50 ms key-up
between two double taps of the same button, FR-37; an early press is deferred, not dropped;
AT-22). Amended again 2026-12-04 to `requirements.md` v1.9 (D20: double-tap gap narrowed to
75–100 ms, so the key is up for at least 50 ms between the two taps; host window
[60, 115] ms). Amended again 2026-12-05 to `requirements.md` v1.10 (D21: single mode works
like a pedal, one tap per press with the double-tap timings, new FR-22; AT-05, AT-09, AT-10
and AT-13 reworded; new AT-23).

> **Traceability note.** Requirement IDs below (`FR-*`, `NFR-*`, `AT-*`, `D*`) are the IDs of
> `requirements.md` and MUST be kept unchanged in the plan, the tasks and code comments
> (Constitution, Principle I). `requirements.md` stays the authoritative source; this spec
> restates its requirements as user-facing behaviour. Hardware wiring (requirements §2) and
> technical constraints (§7) are inputs for `/speckit-plan`, not for this spec.

## User Scenarios & Testing *(mandatory)*

The primary user is a player who wants a small wireless two-key pad that types `1` and `2`
on a Windows or Linux computer, optionally sending each key as a quick, human-like double
tap. A secondary user is the maker who builds, flashes and verifies the device.

### User Story 1 - Pair and type `1` and `2` (Priority: P1)

The user plugs the keypad into USB power, pairs it with a Windows 10/11 or Linux computer
from the normal Bluetooth settings, and types `1` and `2` with the two buttons. With both mode
switches OFF, each button works like a pedal: every press sends exactly one tap of its key (a
short press and release, held 25 ms, the same tap as in double-tap mode), however long the
button is held, so the computer never autorepeats it (D21).

**Why this priority**: Without pairing and basic typing there is no product. This alone is a
usable wireless two-key keyboard.

**Independent Test**: Pair with each host OS and type into a text editor with both switches
OFF (AT-01, AT-02, AT-04, AT-05, AT-14, AT-23).

**Acceptance Scenarios**:

1. **Given** an unpaired keypad and a Windows 11 PC, **When** the user adds it from Bluetooth
   settings, **Then** it appears as `DotaKeypad`, pairs with no passkey and no driver, and is
   shown as a keyboard (AT-01).
2. **Given** an unpaired keypad and a Linux computer, **When** the user scans, pairs, trusts
   and connects, **Then** presses reach a text editor (AT-02).
3. **Given** a paired keypad with both switches OFF, **When** the user taps button 1 twenty
   times and button 2 twenty times, **Then** exactly twenty `1` and twenty `2` appear, and the
   keypad's log shows every tap held 25 ± 5 ms (AT-04).
4. **Given** switch 1 OFF, **When** the user holds button 1 for 2 s and releases it, five
   times, **Then** exactly five `1` appear, with no autorepeat; each tap is sent when the press
   is confirmed and nothing is sent at the release (AT-05, D21).
5. **Given** both switches OFF, **When** the user makes 100 quick taps on button 1, **Then**
   exactly 100 `1` appear: contact bounce never adds or loses a character (AT-14).
6. **Given** a paired keypad, **When** the user presses both buttons at almost the same
   time, **Then** both taps are sent, overlapping if they happen to, and neither delays the
   other (FR-11).
7. **Given** switch 1 OFF and a Linux computer, **When** the user presses button 1 as fast as
   possible, repeatedly, for 20 s, **Then** the number of `1` characters equals the number of
   taps in the log, and in the log the key stays up for at least 50 ms between two taps
   (AT-23, FR-22, FR-37).

---

### User Story 2 - Double-tap mode with human-like timing (Priority: P1)

For each button, the user can flip its toggle switch ON. While it is ON, one press of that
button sends two taps of its key, with a random gap of 75–100 ms between them, so the result
looks like a person double-tapping. A LED next to each switch shows whether that button is
in double-tap mode. Holding the button longer, or releasing it early, changes nothing: one
press always gives exactly two taps.

**Why this priority**: Double-tap mode is the reason the product exists; single mode alone is
a two-key pedal.

**Independent Test**: With switch 1 ON, press button 1 fifty times and measure in the host
timing tool (AT-06 to AT-12, AT-22).

**Acceptance Scenarios**:

1. **Given** switch 1 ON, **When** the user presses button 1 fifty times at least 1 s apart,
   **Then** exactly 100 `1` appear; the keypad's log shows every gap in [75, 100] ms and every
   hold 25 ± 5 ms; on Linux the tap-to-tap intervals measured on the host are in [60, 115] ms,
   the minimum is under 85 ms, the maximum over 90 ms and the standard deviation over 5 ms,
   and each tap is held 25 ± 15 ms, with occasional outliers allowed (AT-06, D15, D18, D20). On
   Windows only the character count is checked on the host (KL1).
2. **Given** switch 1 ON, **When** the user holds button 1 for 3 s, **Then** exactly `11`
   appears, with no autorepeat (AT-07).
3. **Given** switch 1 ON, **When** the user presses button 1 a second time while the double
   tap of the first press is still running (the log shows the second press before tap 2's
   key-up; the double tap ends 100–125 ms after the first press is confirmed), **Then** exactly `11` appears
   for that pair of presses: the second press is ignored, not queued (AT-08).
4. **Given** switch 2 OFF and switch 1 ON, **When** the user presses buttons 1 and 2 at
   about the same time, ten times, **Then** exactly twenty `1` and ten `2` appear, at least
   once key 2's tap falls inside key 1's double tap in the log, and no key stays down (AT-09).
5. **Given** switch 1 OFF, **When** the user presses and holds button 1, turns switch 1 ON
   while still holding, releases, and presses button 1 once more, **Then** exactly `111`
   appears (one tap for the held press, a double tap for the next) and mode LED 1 turns on
   with the switch (AT-10, FR-21).
6. **Given** switch 1 ON, **When** the user presses and holds button 1 and turns switch 1 OFF
   within 100 ms, keeping the button held for 2 s, **Then** exactly `11` appears, with no
   autorepeat (AT-11). The switch may turn OFF after the 100–125 ms double tap has ended; the
   case of the switch turning OFF while it runs is covered by the unit tests (D18).
7. **Given** the computer's Bluetooth is off, **When** the user toggles both switches several
   times and resets the keypad with each switch in each position, **Then** each mode LED
   follows its switch within 50 ms every time, and the keypad does not crash (AT-12).
8. **Given** switch 1 ON and a Linux computer, **When** the user presses button 1 as fast as
   possible, repeatedly, for 20 s, **Then** the number of `1` characters is even and equals
   twice the number of double taps in the log, and in the log the key stays up for at least
   50 ms between the end of one double tap and the start of the next (AT-22, FR-37).

---

### User Story 3 - Always connected, always responsive (Priority: P2)

The user expects the keypad to behave like a wired keyboard: it reconnects by itself after a
power cut or a Bluetooth drop, never leaves a key stuck down, and the keypad sends the first
press after a long pause as fast and as accurately timed as any other press (on Windows the
computer may still receive tap 1 late, known limitation KL1). It works at 5 m through one
interior wall and stays stable for a full 8-hour session.

**Why this priority**: The keypad is usable without this (P1/P2 work at the desk), but
dropped first presses, stuck keys and manual reconnects make it unreliable in real use.

**Independent Test**: Power-cycle, Bluetooth-drop, idle and range tests on Windows 11 and
Linux (AT-03, AT-13, AT-15, AT-17, AT-18, AT-21).

**Acceptance Scenarios**:

1. **Given** a keypad bonded to a host that is on, **When** the keypad is power-cycled,
   **Then** it reconnects within 10 s and the first press after reconnecting works (AT-03).
2. **Given** switch 1 OFF and button 1 held (one `1` typed), **When** the host's Bluetooth is
   turned off, the button released, and Bluetooth turned back on, **Then** nothing else is
   typed, after reconnecting no key is stuck, and typing works normally (AT-13).
3. **Given** switch 1 ON, **When** the keypad is left idle for 30 s and then button 1 is
   pressed once, repeated 10 times, **Then** each press gives exactly `11`, each interval is
   in [60, 115] ms (guidance only on Windows, KL1), and the diagnostic log shows the link did
   not slow down during the idle period (AT-15).
4. **Given** the keypad 5 m from the host with one interior wall between them, **When** the
   user makes 100 presses in double-tap mode, **Then** exactly 200 characters appear and there
   is no disconnect (AT-17).
5. **Given** a connected keypad, **When** it is kept connected for 8 h and the single-tap and
   double-tap tests are run at the start and end, **Then** there is no reset and both tests
   pass (AT-18).
6. **Given** the keypad connected to Windows 11 or Linux, **When** it sits idle for 5 min,
   **Then** the diagnostic log shows full processor speed, no sleep, and a link speed that
   never drops during idle (AT-21).

---

### User Story 4 - See Bluetooth state and reset pairing (Priority: P3)

The keypad usually sits in an enclosure, so a status LED shows the Bluetooth state at a
glance: fast blink when it is waiting to be paired with a new computer, slow blink while it
waits for its known computer, steady on when connected and ready. To move the keypad to a
different computer, the user holds both buttons while powering it on for 3 s; the keypad
forgets the old computer and enters pairing mode.

**Why this priority**: Pairing a first host works without it (US1), but without a status
indicator and a reset gesture the user cannot tell why the keypad is silent or move it to
another computer.

**Independent Test**: Walk the keypad through all Bluetooth states and the reset gesture
while watching the status LED (AT-16, AT-20).

**Acceptance Scenarios**:

1. **Given** a keypad with no stored pairing, **When** it powers up, **Then** the status LED
   blinks fast (4 Hz); **When** a host pairs, **Then** it is steady on; **When** the host's
   Bluetooth is turned off, **Then** it blinks slowly (1 Hz); **When** the host reconnects,
   **Then** it is steady on again. The on-board LED mirrors the status LED throughout (AT-20).
2. **Given** a paired keypad, **When** the user holds both buttons while plugging it in and
   keeps holding for 3 s, **Then** the status LED switches to the fast blink at 3 s, no `1`
   or `2` is typed, the old host can no longer connect until it pairs again, and after a new
   pairing the LED is steady on (AT-16).
3. **Given** a paired keypad, **When** the user holds both buttons at power-up for only 1 s,
   **Then** the keypad starts normally and keeps its pairing (AT-20).

---

### User Story 5 - Verify timing and diagnose problems (Priority: P3)

The maker connects the keypad to a computer's USB port and reads a diagnostic log that shows
the device identity and settings at start-up, every Bluetooth event, the link parameters the
host granted, every key event with a millisecond timestamp, and every switch change. A
self-contained web page opened in a browser on the host measures key timing and summarises
the double-tap intervals.

**Why this priority**: Needed to prove the timing and power requirements (AT-06, AT-15,
AT-19, AT-21), but it does not change what the end user experiences.

**Independent Test**: Read the log during AT-01 to AT-06 and use the timing page for AT-06
(AT-19).

**Acceptance Scenarios**:

1. **Given** the keypad on USB with a serial monitor open, **When** it boots, pairs and is
   used, **Then** the log shows a start-up banner and every Bluetooth, key and switch event
   with timestamps (AT-19).
2. **Given** the timing page open in a supported browser, **When** the user presses keys `1`
   and `2`, **Then** the page lists each down/up event with time, hold duration and interval
   since the previous down of the same key, marks host autorepeat events and leaves them out
   of the statistics, and shows min, max, mean and standard deviation of intervals under
   1000 ms for each key separately; a Clear button resets it (FR-61).

---

### Edge Cases

- **Bounce and glitches**: input changes shorter than 25 ms produce no key event and no LED
  change (FR-52).
- **Same-button press during its own double-tap**: ignored, not queued (FR-34). The other
  button keeps working normally (FR-11).
- **Short key-up between the two taps**: with a gap of 50–100 ms (D18) and a 25 ms hold, the
  key was up for as little as 25 ms between the taps, and a Linux test lost one tap of a
  normally paced double tap whose key-up was 30 ms, although the keypad sent all four events
  on time. The gap is therefore at least 75 ms, so the key is up for at least 50 ms (D20).
- **Same-button press less than 50 ms after its previous double tap ended**: the press is
  kept, and its double tap starts once the key has been up for 50 ms (FR-37). Without this,
  a key-up and the next key-down of the same key can reach the computer together, and some
  applications (those that read key state once per frame, or treat a release followed at
  once by a press as autorepeat) merge two taps into one, so an odd number of characters
  appears (D19). During the wait, further presses are ignored, releasing the button changes
  nothing, the mode stays double-tap, and a link drop cancels the double tap.
- **Button held in single mode**: one tap is sent at the press; holding longer or releasing
  sends nothing, so the computer never autorepeats (FR-20, D21).
- **Same-button press during its own single tap, or less than 50 ms after its previous tap or
  double tap ended**: a press during the 25 ms tap is ignored, not queued; a later press that
  comes too soon is kept and its tap starts once the key has been up for 50 ms, as in
  double-tap mode (FR-22, FR-34, FR-37). The same 50 ms applies when the mode changes between
  two presses (single after double, double after single).
- **Switch turned ON during a single tap, or while the button is still held after it**: the
  single tap finishes as it started and the held press never starts a double tap; the next
  press is a double tap (FR-21).
- **Switch turned OFF during a double tap**: both taps still complete; the still-held button
  never produces a single-mode key-down afterwards (FR-35).
- **Link lost during a single tap or double tap, or while its start is deferred**: the
  sequence is cancelled and all keys are released, so nothing is stuck on reconnect (FR-07,
  FR-22, FR-36).
- **Presses while not connected, or connected but not yet authenticated**: dropped, not
  queued and not replayed later; LEDs keep working (FR-06).
- **Buttons held at power-up**: a button that is down at boot sends nothing until it has been
  released once (FR-08).
- **Pairing-reset gesture released early** (either button before 3 s): normal start, pairing
  kept (FR-08).
- **Host refuses the fast link parameters**: the keypad asks again at most 3 times per
  connection, then accepts what the host grants and logs it (FR-09).
- **Long idle**: no slowdown of the link; the first press after any idle period is neither
  lost nor mistimed by the keypad (NFR-04). On Windows the computer may receive its tap 1 late
  (KL1).
- **Power bank that switches off at low load**: host-side issue, not a firmware defect
  (requirements §2.2).
- **Windows caches the keyboard description**: after a change to the device name or key
  description, the device must be removed and paired again on Windows (requirements §7.3).
- **Windows first-report delay after idle** (known limitation KL1): on Windows 11, after about
  2 s without key traffic, tap 1 of a press reaches the computer 60–80 ms late, with its down
  and up together, so it arrives at about the same time as tap 2. The keypad's own timing is
  correct and every press still gives two characters in order, but the host-side timing
  checks do not hold on Windows, and an application that samples key state once per frame may
  see one press. Accepted while the keypad is used on Linux (D18).
- **Non-US layouts** where the top-row keys do not type `1`/`2` (e.g. AZERTY): out of scope.

## Requirements *(mandatory)*

### Functional Requirements

**Bluetooth keyboard and pairing**

- **FR-01**: The keypad MUST act as a standard Bluetooth Low Energy keyboard and pair with
  Windows 10/11 and Linux (BlueZ) with no drivers.
- **FR-02**: It MUST advertise the name `DotaKeypad` and the manufacturer `DIY`; both are
  build-time settings; the name is at most 29 characters.
- **FR-03**: Pairing MUST need no passkey ("Just Works"). The pairing MUST survive restarts
  so a paired host reconnects automatically.
- **FR-04**: After a disconnect, the keypad MUST become discoverable again and accept the
  paired host's reconnection with no user action.
- **FR-05**: The keypad MUST transmit at its maximum radio power (+9 dBm) for advertising and
  every connection, and MUST never lower it.
- **FR-06**: While no host is connected **and** authenticated, key events MUST be dropped,
  not queued. The LEDs MUST keep working.
- **FR-07**: On disconnect, any running single tap or double tap MUST be cancelled and all
  keys released.
- **FR-08**: Holding both buttons at power-up or reset for 3000 ms MUST erase all stored
  pairings and enter pairing mode; the status LED switches to the fast blink at 3 s. Buttons
  held at boot send no key events until released once. Releasing either button before 3 s
  starts the keypad normally with its pairing kept.
- **FR-09**: On every connection, and again when the host applies slower values (at most 3
  times per connection), the keypad MUST request the fastest link: 7.5 ms interval, zero
  latency, 3000 ms supervision timeout. It MUST never request slower values, including after
  idle. The host decides the final values; the keypad logs them.

**Key mapping**

- **FR-10**: Button 1 MUST send the top-row `1` key, button 2 the top-row `2` key, with no
  modifiers. Numeric-keypad keys MUST NOT be used.
- **FR-11**: The two buttons MUST work independently in any combination of states and modes;
  every key currently down is reported together (e.g. a single tap of `1` during a double tap
  of `2`).

**Single mode (switch OFF)**

- **FR-20**: Like a pedal, a confirmed press MUST send one tap at once, without waiting for
  release: key down, held 25 ms (the same hold as FR-31), key up (D21). Holding or releasing
  the button MUST NOT affect it: one press gives exactly one tap. The key is down only for the
  hold, so the host's key repeat does not start, and the keypad MUST NOT generate repeats.
- **FR-21**: The mode of a press is the one read when the press is confirmed. If the switch
  turns ON during a single tap, or while its start is deferred (FR-37), the single tap MUST
  finish as it started; that press MUST NOT start a double tap, even if the button is still
  held. The new mode applies from the next press.
- **FR-22**: A single tap counts as a sequence of one tap: a new press of the same button
  during it, or while its start is deferred, MUST be ignored, not queued (FR-34); a link drop
  MUST cancel it and release all keys (FR-36); and the 50 ms minimum key-up between two
  sequences of the same button applies whatever their modes (FR-37) (D21).

**Double-tap mode (switch ON)**

- **FR-30**: A confirmed press MUST start a double tap at once (tap 1, gap, tap 2) without
  waiting for release.
- **FR-31**: Each tap MUST be key down, held 25 ms (D18), then key up (build-time setting).
- **FR-32**: The time from key-down of tap 1 to key-down of tap 2 MUST be a uniformly
  distributed random whole number of milliseconds in [75, 100] inclusive (D20), newly drawn from
  a hardware random source for every double tap. Both limits are build-time settings.
- **FR-33**: Holding or releasing the button MUST NOT affect a running double tap; one press
  gives exactly two taps, with no repeat.
- **FR-34**: A new press of the same button during its double tap, or while its start is
  deferred (FR-37), MUST be ignored, not queued. A press of the other button is processed
  normally.
- **FR-35**: If the switch turns OFF during a double tap, both taps MUST still be sent; a
  press that started in double-tap mode never produces a single-mode key-down.
- **FR-36**: If the link drops during a double tap, or while its start is deferred (FR-37),
  it MUST be cancelled and all keys released.
- **FR-37**: Between two sequences of the same button (single taps or double taps, in any
  combination, FR-22), the key MUST stay up for at least 50 ms (build-time setting), from the
  last key-up of one to the first key-down of the next (D19, D21). A press confirmed earlier
  MUST NOT be dropped: its sequence starts as soon as the 50 ms have passed, keeping the mode
  read at the press. The other button is never delayed.

**Mode switches and LEDs**

- **FR-40**: The switches MUST be read continuously with the same debounce as the buttons; a
  change MUST take effect within 50 ms.
- **FR-41**: Mode LED *n* MUST be on exactly while switch *n* is ON, following a confirmed
  change within 50 ms, in every Bluetooth state (unpaired, advertising, connected,
  disconnected).
- **FR-42**: At boot all LEDs MUST start off, then the mode LEDs are set from the switches; a
  wrong LED state MUST NOT be visible for more than 50 ms.
- **FR-43**: The status LED MUST show: **pairing mode** (no stored pairing) fast blink 4 Hz
  (125 ms on / 125 ms off); **waiting for the paired host** (advertising, or connected but not
  yet authenticated, with a stored pairing) slow blink 1 Hz (500 ms / 500 ms); **connected
  and authenticated** steady on. The on-board LED MUST mirror it. Timings are build-time
  settings. The pattern MUST change within 100 ms of a state change.

**Inputs**

- **FR-50**: Buttons and switches are active when closed to ground (pressed / ON).
- **FR-51**: An input change MUST be accepted only after the input has been stable for 25 ms
  (build-time setting), for buttons and switches alike.
- **FR-52**: Glitches shorter than 25 ms MUST NOT produce key events or LED changes.

**Diagnostics and test tools**

- **FR-60**: The keypad MUST write a diagnostic log over its USB serial port (115200 baud)
  with: at boot, firmware version, chip model and revision, processor speed, Bluetooth
  address and transmit power; Bluetooth events (advertising, connected, authenticated,
  disconnected); granted link parameters at connect and at every update; every key event with
  a millisecond timestamp, key, down/up and mode; every confirmed switch change. The log
  level is a build-time setting (INFO by default). Logging MUST NOT delay key handling.
- **FR-61**: The repository MUST contain a single self-contained web page (`tools/keytest.html`,
  no external dependencies) that records key `1`/`2` down/up events with high-resolution
  timestamps; shows a table of time, key, down/up, hold duration and interval since the
  previous down of the same key; marks host autorepeat events and excludes them from
  statistics; shows min, max, mean and standard deviation of same-key intervals under
  1000 ms for `1` and `2` separately; has a Clear button; and works in current Chrome,
  Firefox and Edge on Windows and Linux, and Safari and Chrome on macOS.

### Non-Functional Requirements

- **NFR-01 Responsiveness**: The keypad MUST hand each key report to its Bluetooth stack
  within 5 ms of a confirmed press or release; a tap 1 deferred by FR-37 within 5 ms of the
  end of the deferral (D19), for single taps too (D21). End-to-end latency to the computer also depends on the Bluetooth
  connection interval.
- **NFR-02 Timing accuracy**: On the keypad (log timestamps), tap hold (single and
  double-tap mode) and tap-to-tap interval MUST be within ±5 ms of target. On the host (timing page), double-tap
  intervals SHOULD be in [60, 115] ms; occasional host-side outliers do not fail this
  requirement, because the purpose is a varying, not a constant, delay (requirements D15).
  On Windows the host-side window does not apply after an idle pause (KL1).
- **NFR-03 Non-blocking**: Key handling MUST never wait or stall; inputs MUST be sampled at
  least every 2 ms.
- **NFR-04 No idle slowdown**: The link MUST stay at the FR-09 parameters however long the
  keypad is idle. Keeping it "busy" with fake or empty key events MUST NOT be used. A press
  after any idle period MUST NOT be lost and MUST meet NFR-02.
- **NFR-05 Reliability**: 8 h of continuous connection with periodic use: no resets, no stuck
  keys, no lost or duplicated presses. The hang watchdog stays enabled.
- **NFR-06 Reconnect**: After a power cycle, a paired host MUST reconnect within 10 s with no
  user action.
- **NFR-07 Configuration**: All pins, timings, names, transmit power and log level MUST be
  build-time settings in one configuration file.
- **NFR-08 Testable logic**: Debounce, the single/double-tap behaviour, the double-tap timing
  and the LED logic MUST be testable on the development computer without the board, with
  automated tests covering FR-08, FR-11, FR-20–FR-37, FR-41, FR-43 and FR-51–FR-52.
- **NFR-09 Build quality**: The firmware build and the automated tests MUST pass, and project
  code MUST build with no warnings at a strict warning level.
- **NFR-10 Reproducibility**: Every tool and library version MUST be pinned.
- **NFR-11 Radio**: Wi-Fi MUST stay off; only Bluetooth Low Energy is used.
- **NFR-12 No power saving**: The keypad is USB-powered and MUST NOT use any power-saving
  feature: full processor speed at all times (logged at boot), no sleep of any kind, no radio
  sleep, fastest link (FR-09, NFR-04), maximum transmit power (FR-05), and continuous
  advertising while disconnected with no timeout or slow phase (target advertising interval
  20–30 ms).

### Key Entities

- **Key channel**: one per button. Holds its key (`1` or `2`), the mode of its current press
  (single or double-tap, read from its switch at the press), and its state (idle, sequence
  waiting for the 50 ms minimum key-up (FR-37), single tap or double tap running, waiting for
  release after boot or after a sequence).
- **Single tap**: one tap of one key with the same fixed hold as a double tap (25 ms), sent
  at the confirmed press; a sequence of one tap (FR-22, D21).
- **Double-tap sequence**: two taps of one key with a fixed hold (25 ms) and a random gap
  (75–100 ms, key-down to key-down), drawn fresh for each press, so the key is up for at
  least 50 ms between the taps (D20); can be cancelled only by a
  link loss.
- **Mode switch / mode LED**: one pair per button; the LED reflects the confirmed switch
  position.
- **Pairing (bond)**: the stored trust relationship with one host; survives restarts; erased
  by the pairing-reset gesture.
- **Bluetooth state**: pairing mode, waiting for paired host, connected and authenticated;
  drives the status LED pattern and whether key events are sent or dropped.
- **Build-time configuration**: the single set of pins, timings, names, transmit power and
  log level.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A user pairs the keypad with Windows 11 and with Linux using only the operating
  system's own Bluetooth settings, with no driver and no passkey, on the first attempt
  (AT-01, AT-02).
- **SC-002**: In single mode, 100% of presses produce exactly one character, however long the
  button is held: 20/20 per key in AT-04, 5/5 two-second holds with no autorepeat in AT-05,
  and 100/100 quick taps in AT-14.
- **SC-003**: In double-tap mode, 50 presses produce exactly 100 characters; on Linux the
  measured intervals fall in [60, 115] ms (occasional outliers allowed, D15), with
  min < 85 ms, max > 90 ms and standard deviation > 5 ms, so the gaps visibly vary like a
  human's (AT-06). On Windows only the character count is measured on the host (KL1).
- **SC-004**: After 30 s of idle, 10 out of 10 first presses produce exactly two characters,
  correctly timed in the keypad's log, and on Linux also on the host (AT-15, KL1).
- **SC-005**: After a power cycle, the keypad is back in use within 10 s with no user action
  (AT-03).
- **SC-006**: Over an 8-hour session there are zero resets, zero stuck keys and zero lost or
  duplicated presses (AT-18).
- **SC-007**: At 5 m through one interior wall, 100 double-tap presses produce exactly 200
  characters with zero disconnects (AT-17).
- **SC-008**: Mode LEDs match their switches within 50 ms in 100% of trials in every
  Bluetooth state, and the status LED pattern matches the Bluetooth state within 100 ms
  (AT-12, AT-20).
- **SC-009**: In every disconnect scenario tested, zero keys remain stuck down after
  reconnecting (AT-13).
- **SC-010**: Every acceptance test AT-01 to AT-23 passes on both Windows 11 and Linux,
  unless the test names one OS; on Windows the host-side timing guidance is excepted (KL1).
- **SC-011**: When button 1 is pressed as fast as possible in double-tap mode for 20 s, the
  computer always receives an even number of characters, exactly two per double tap, and
  never a merged pair (AT-22).
- **SC-012**: When button 1 is pressed as fast as possible in single mode for 20 s, the
  computer receives exactly one character per tap in the log, and never a merged or extra
  one (AT-23).

## Assumptions

- The host uses a keyboard layout where the top-row digit keys type `1` and `2` (e.g. US or
  UK QWERTY); other layouts are out of scope.
- One host is connected at a time; multi-host is out of scope.
- The keypad is always powered over USB-C (charger, power bank or computer port); there is no
  battery, and power consumption is not a goal (D1).
- Linux is the primary host for now (D18). Windows 11 stays a supported host, with the
  first-report delay after idle accepted as known limitation KL1.
- Required range is 5 m through one interior wall (open question Q4, default applies).
- Hardware is the ESP32 dev board, pin map and wiring of requirements §2; the plan uses them
  as given.
- Keys, timings and names are fixed at build time; changing them at runtime is out of scope.
- macOS is the development computer only; macOS, iOS and Android are not acceptance hosts.
- Out of scope (requirements §6): battery and power optimisation (forbidden, NFR-12), Wi-Fi,
  OTA updates, app or web configuration, Bluetooth Classic, numeric-keypad keys.

## Dependencies

- **Bluetooth keyboard library choice**: decided in `/speckit-plan` after the library spike
  of requirements §7.4, including how the library's idle link slowdown is removed (NFR-04,
  D14).
- **Technical constraints**: toolchain, library versions, project structure and hardware
  limits from requirements §2 and §7 and the constitution apply to the plan.
