# OI-001: One tap of a double tap is sometimes lost on Linux

| | |
|---|---|
| Status | **Open**, paused 2026-12-04 |
| Affects | Double-tap mode, Linux host. Seen on button 2 (and on button 1 when spamming) |
| Branch | `d18-gap-50-100` (requirements v1.9: D18, D19, D20) |
| Firmware on the board at pause | D20 build: hold 25 ms, gap 75–100 ms, ≥ 50 ms key-up between sequences |
| Related | requirements D18, D19, D20; research R8, R9, R13; tasks T082, T089; [logs](../specs/001-ble-two-key-keypad/logs/) |

## Symptom

In double-tap mode, a single press sometimes gives one character on the Linux computer
instead of two. It is rare: about 1 in 50–100 presses at a normal pace (about one press a
second). It first showed up as an odd character count when button 1 was pressed very fast.
It happened both on `main` (gap 100–250 ms, hold 40 ms) and on this branch.

The program the characters were counted in is not recorded yet (text editor or game).

## What is known

- **The board sends every tap.** In both captures below, every sequence was 4 events (down, up,
  down, up) in order, each handed to the Bluetooth stack within 1 ms of its scheduled time.
  The library's notify retry loop delays a report by ≥ 1 ms per retry, so a latency of ≤ 1 ms
  means the stack accepted each report on the first or second try. There were no `W`/`E` log
  lines, no drops and no disconnects, and the link stayed at 7.5 ms / latency 0.
- **The tap is lost between the board's Bluetooth stack and the program on Linux.** Where
  exactly (radio, BlueZ, kernel input, or the program) is not known.
- **It is not the key-up time between the taps** (refuted by the D20 retest, below).
- **The spam case had a second, separate cause that is fixed**: a new sequence could start
  0 ms after the previous one ended (D19, below).

## Investigation flow

### Step 1: odd count when spamming button 1 (fixed, D19)

- Report: pressing button 1 very fast in double-tap mode sometimes gives an odd number of
  characters, on `main` and on this branch.
- Code review: `KeyChannel` emits exactly down, up, down, up per sequence, but a press confirmed
  on the tick of tap 2's key-up started the next sequence on the same tick (`poll()` ends the
  sequence, then `step()` starts the next). The host then sees `up` and `down` of the same key
  0–8 ms apart, usually in the same 7.5 ms connection event, and programs that sample key state
  per frame or treat release-then-press as autorepeat merge them.
- Fix: FR-37 / D19. At least 50 ms key-up between two sequences of the same button. An early
  press is deferred, not dropped. A unit test reproduced the bug first ("Expected 275 Was 225":
  tap 1 on the same tick as the previous tap 2 key-up). 11 new tests, 57/57 pass.
- Hardware check AT-22 (T082) is **not run yet**.

### Step 2: one tap lost at a normal pace (D19 build) → hypothesis "key-up too short"

- Report: a double tap on button 2, pressed at a normal pace, gave one character.
- Serial capture, Mac clock 15:13–15:15:
  [d20-linux-btn2-lost-tap.log](../specs/001-ble-two-key-keypad/logs/d20-linux-btn2-lost-tap.log).
  44 sequences, all complete. Holds 24–25 ms, gaps 51–98 ms, key-up between the taps 26–73 ms,
  ≥ 689 ms between sequences (D19 never involved).
- Failing sequence (15:14:43.198, board 65 580 ms): down 65580, up 65605, down 65635, up 65660:
  **key-up 30 ms**, the second shortest of the run.
- Hypothesis: a 25–30 ms release, shifted by up to 7.5 ms per event on the radio, is missed by
  a program that samples key state. Decision D20 (user option A): gap 75–100 ms, so the key-up
  is ≥ 50 ms. Implemented (tasks T083–T088), flashed.

### Step 3: retest with the D20 build → hypothesis refuted

- Serial capture, Mac clock 15:20–15:27:
  [d20-linux-btn2-check.log](../specs/001-ble-two-key-keypad/logs/d20-linux-btn2-check.log).
  105 sequences, all complete. Gaps 75–100 ms, key-up between the taps 50–75 ms, holds 24–25 ms,
  max latency 1 ms, ≥ 1066 ms between sequences.
- The last sequence lost a tap again (15:26:45.829, board 350 621 ms): down 350621, up 350646,
  down 350716, up 350741: **key-up 70 ms**. So the key-up length is not the cause.
- T089 therefore fails; D20 did not fix the issue.

## Remaining hypotheses

| # | Hypothesis | How to tell (with `evtest`) | Fix if true |
|---|---|---|---|
| H1 | **The 25 ms hold is too short after radio jitter.** Reports go out only at connection events (every 7.5 ms); a report that must be retransmitted arrives one interval later. Tap 1's down can arrive late and its up on time, so Linux sees a press of ~10 ms, which a program that samples key state (e.g. 60 times a second) can miss completely. Fits the rarity. The old 40 ms hold would survive one retransmission. | 4 `KEY_2` events, one press (value 1 → value 0) much shorter than 25 ms, e.g. < 15 ms | Longer hold, e.g. `TAP_HOLD_MS` = 40; to keep ≥ 50 ms key-up the gap minimum becomes ≥ 90 ms |
| H2 | **The program loses one of two normal taps** (its own input handling) | 4 `KEY_2` events with normal timing (holds ~25 ms) | Depends on the program; longer taps likely still help |
| H3 | **A report is lost in BlueZ / the kernel** | Only 2 `KEY_2` events for that press | Investigate the host stack (`btmon` capture) |

## Next steps

1. Run the serial capture on the Mac (below) and, at the same time, on the Linux machine:
   ```sh
   sudo evtest   # choose the DotaKeypad device; prints every key event with a timestamp
   ```
   Press button 2 (switch 2 ON) at a normal pace until a tap is lost. Copy the last `KEY_2`
   lines of the failing press and compare them with the board log of the same press.
2. Record which program the characters are counted in (text editor or game, and its frame rate
   if it is a game).
3. Decide by the table above. If D20 turns out not to matter, consider going back to the
   50–100 ms gap (D18), which was the original wish.
4. Run AT-22 (T082) for the D19 fix, and close T089 with the result.

## How to capture the board's serial log

The board is on `/dev/cu.usbserial-1140` (CH340). `pio` is `~/.platformio/penv/bin/pio`, and
its Python has `pyserial`. Things to know on this Mac:

- **Opening the port usually resets the board** (the board then reconnects within ~3 s). The log
  is only live; nothing is stored on the board, so start the capture *before* reproducing.
- **Only one reader at a time.** Two readers split the data and fail with "device reports
  readiness to read but returned no data". Stop an old capture by the PID that holds the port
  (`lsof -t /dev/cu.usbserial-1140`), not with `pkill` on the shell.
- UltiMaker Cura grabs the port too; quit it before capturing.

Capture with the Mac's clock on every line (one hour):

```sh
~/.platformio/penv/bin/python -I - <<'EOF'
import serial, time, datetime
s = serial.Serial(); s.port = '/dev/cu.usbserial-1140'; s.baudrate = 115200; s.timeout = 0.5
s.dtr = False; s.rts = False
s.open()
out = open('capture.log', 'w'); end = time.time() + 3600; pending = b''
while time.time() < end:
    pending += s.read(4096)
    while b'\n' in pending:
        line, pending = pending.split(b'\n', 1)
        stamp = datetime.datetime.now().strftime('%H:%M:%S.%f')[:-3]
        out.write(stamp + ' ' + line.decode('utf-8', 'replace').rstrip('\r') + '\n'); out.flush()
EOF
```

Each key event is a line such as `[ 350621] I KEY 2 down mode=double tap=1 t0=350621`: board
time in ms, key, direction, mode, which tap of the sequence, and the core's scheduled time.
A complete sequence is `tap=1` down/up then `tap=2` down/up; the gap is tap 2 down − tap 1 down.
