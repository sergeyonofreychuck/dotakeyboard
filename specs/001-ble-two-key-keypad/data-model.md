# Data Model: BLE Two-Key Keypad

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

All entities below live in `lib/keypad_core/` (plain C++, no Arduino/BLE), except where marked
*device side*. Times are `uint32_t` milliseconds from the injected `Clock`. All comparisons are
wrap-safe (`now - t >= d`). Configuration names refer to `include/config.h`
([contracts/config.md](contracts/config.md)).

---

## 1. Debounced input (`Debouncer`): FR-50, FR-51, FR-52

One instance per input: `BTN_1`, `BTN_2`, `SW_DOUBLE_1`, `SW_DOUBLE_2`.

| Field | Type | Meaning |
|---|---|---|
| `stable` | bool | accepted state (true = pressed / ON = pin LOW) |
| `candidate` | bool | last raw sample that differs from `stable` |
| `candidateSince` | ms | when `candidate` was first seen |

**Rules**
- First sample after boot is accepted as `stable` immediately, with no event. This lets the
  mode LEDs and the "held at boot" rule act on the first tick (FR-42, FR-08).
- A raw sample equal to `stable` clears the candidate. A glitch shorter than `DEBOUNCE_MS`
  therefore leaves no trace (FR-52).
- A candidate that holds for `DEBOUNCE_MS` (25 ms) becomes `stable` and emits one edge event:
  `Pressed` or `Released` (FR-51).
- Also reports `rawPressStart`: the tick at which a new press candidate first appears
  (used only for the optional link wake, research R9).

## 2. Key channel (`KeyChannel`): FR-10, FR-11, FR-20–FR-37 (D21: single tap = sequence of one tap)

One per button; `key` ∈ {`KEY_1` = 0x1E, `KEY_2` = 0x1F}. Channels share nothing except the
`HidSink`, so they are independent (FR-11).

| Field | Type | Meaning |
|---|---|---|
| `key` | HID usage | 0x1E or 0x1F |
| `state` | enum | `Idle`, `Deferred`, `Tap1Down`, `Gap`, `Tap2Down`, `WaitRelease` (`SingleHeld` removed, D21) |
| `seqMode` | `Single`/`Double` | mode of the current press, fixed at its press edge (FR-21, FR-35, D21) |
| `t0` | ms | tick at which tap 1 key-down (the only tap of a single tap) was emitted |
| `gapMs` | uint16 | drawn per double-tap sequence only, ∈ [`DOUBLE_GAP_MIN_MS`, `DOUBLE_GAP_MAX_MS`]; a single tap draws nothing |
| `buttonDown` | bool | debounced button state (tracked in every state) |
| `lastUp` | ms | tick of the last key-up of the previous sequence: tap 2 of a double tap or the single tap (FR-37, D19, D21) |
| `hasLastUp` | bool | `lastUp` is valid and less than `DOUBLE_REPEAT_GAP_MS` ago; false at boot, cleared once the gap has passed |

The **mode** is read from the debounced switch at the moment of a press edge and stored in
`seqMode` for the whole sequence, including a deferral. Switch changes never affect a channel
(FR-21, FR-35); `onSwitchOn()` is removed (D21).

### State transitions

| From | Event / condition | Action (to `HidSink`) | To |
|---|---|---|---|
| *(boot)* | button pressed at first sample | — | `WaitRelease` (FR-08) |
| *(boot)* | button released at first sample | — | `Idle` |
| `Idle` | raw press candidate appears, wake enabled | `wake()` (R9, optional) | `Idle` |
| `Idle` | `Pressed` (either mode), `hasLastUp` and `now − lastUp < DOUBLE_REPEAT_GAP_MS` | `seqMode = mode` | `Deferred` (FR-37, FR-22) |
| `Idle` | `Pressed` (either mode), otherwise | `seqMode = mode`; *start* | `Tap1Down` (FR-20, FR-30) |
| `Deferred` | `now − lastUp ≥ DOUBLE_REPEAT_GAP_MS` | *start* | `Tap1Down` (FR-37, FR-22) |
| `Tap1Down` | `now − t0 ≥ TAP_HOLD_MS`, `seqMode` Single | `keyUp(key)`; `lastUp = now`; `hasLastUp = true` | `buttonDown ? WaitRelease : Idle` (FR-20, FR-31, FR-37) |
| `Tap1Down` | `now − t0 ≥ TAP_HOLD_MS`, `seqMode` Double | `keyUp(key)` | `Gap` (FR-31) |
| `Gap` | `now − t0 ≥ gapMs` | `keyDown(key)` | `Tap2Down` (FR-32) |
| `Tap2Down` | `now − t0 ≥ gapMs + TAP_HOLD_MS` | `keyUp(key)`; `lastUp = now`; `hasLastUp = true` | `buttonDown ? WaitRelease : Idle` (FR-33, FR-35, FR-37) |
| `Idle`/`WaitRelease` | `hasLastUp` and `now − lastUp ≥ DOUBLE_REPEAT_GAP_MS` | `hasLastUp = false` | unchanged (wrap safety) |
| `Deferred`/`Tap1Down`/`Gap`/`Tap2Down` | `Pressed` / `Released` of this button | — (only `buttonDown` updates) | unchanged (FR-20, FR-22, FR-33, FR-34, FR-37) |
| any | switch changes | — | unchanged (FR-21, FR-35, FR-37) |
| `WaitRelease` | `Released` | — | `Idle` |
| any | **link lost** | cancel; core emits one `releaseAll()` | `buttonDown ? WaitRelease : Idle` (FR-07, FR-22, FR-36) |

*start* = `keyDown(key, seqMode)`; `t0 = now`; if `seqMode` is Double, `gapMs = draw()`
(FR-30, FR-32). Every `keyDown`/`keyUp` carries `seqMode`.

**Invariants** (unit-tested)
- A press that started in single mode produces exactly 1 key-down and 1 key-up, `TAP_HOLD_MS`
  apart, however long the button is held, or is cancelled by link loss; it never starts a
  double tap (FR-20, FR-21, FR-22, constitution V).
- A press that started in double-tap mode produces exactly 2 key-downs and 2 key-ups, or is
  cancelled by link loss, and never produces a single-mode key-down (FR-33, FR-35).
- The channel never emits two key-downs without a key-up between them, so no key is stuck.
- Between the last key-up of one sequence and the first key-down of the next sequence of the
  same channel there are at least `DOUBLE_REPEAT_GAP_MS`, whatever the two modes (FR-37, D19,
  D21). A press that reaches `Deferred` always produces its full sequence (1 or 2 taps, per
  `seqMode`), or is cancelled by link loss before emitting anything.
- `TAP_HOLD_MS < DOUBLE_GAP_MIN_MS` (static_assert), so taps never overlap. With the D20
  values (25 < 75) the key is up for at least 50 ms between the taps, and a sequence lasts
  100–125 ms from the confirmed press.

## 3. Gap draw (`GapSource`): FR-32

`draw()` returns a uniform integer in `[min, max]` inclusive, using rejection sampling over
`Random::next()` (32-bit). A new draw happens for every sequence. Unit tests check bounds
and the distribution (χ² over many draws with a seeded test `Random`), and that both ends of
the range can come out.

## 4. Mode switch and mode LED: FR-40, FR-41, FR-42

| Field | Type | Meaning |
|---|---|---|
| `switchOn[n]` | bool | debounced `SW_DOUBLE_n` (LOW = ON) |
| `modeLed[n]` | bool | output level for `LED_DOUBLE_n` |

Rule: `modeLed[n] = switchOn[n]` on every tick, in every link state (FR-41). At boot the
device side drives all four LED pins LOW before the first tick (FR-42). The first tick sets
the mode LEDs from the first sample, about 1 ms after boot code starts.

## 5. Link state (`LinkState`): FR-06, FR-43

Produced *device side* by the `hid` task, consumed by the core each tick.

| Value | Condition | Status LED |
|---|---|---|
| `Pairing` | no bond stored, or the gesture just cleared the bonds | fast blink, 125/125 ms |
| `Waiting` | ≥ 1 bond stored and not (`connected` ∧ `authenticated`) | slow blink, 500/500 ms |
| `Ready` | `isPaired()` true | steady on |

- **Link lost** = transition `Ready → (Pairing | Waiting)`. The core reacts once per transition.
- Key commands are emitted by the core whatever the state. The `hid` task drops them unless
  `isPaired()` is true at the moment of sending (FR-06). Nothing is queued for later.

## 6. Status LED pattern (`StatusLed`): FR-43

| Field | Type | Meaning |
|---|---|---|
| `pattern` | enum | `FastBlink`, `SlowBlink`, `On` |
| `phaseStart` | ms | tick at which the current pattern started |

Rule: on a pattern change, `phaseStart = now` and the LED goes ON right away, so the change is
visible within one tick (≤ 100 ms required). Level = `((now − phaseStart) / halfPeriod) % 2 == 0`.
`LED_BOARD` mirrors `LED_STATUS` (FR-43).

## 7. Boot gesture (`BootGesture`): FR-08

| Field | Type | Meaning |
|---|---|---|
| `state` | enum | `Armed`, `Holding`, `Fired`, `Aborted` |
| `bootTime` | ms | first tick |

| From | Condition | Action | To |
|---|---|---|---|
| `Armed` | first sample: both buttons pressed | — | `Holding` |
| `Armed` | first sample: not both pressed | — | `Aborted` |
| `Holding` | either button debounced `Released` | — | `Aborted` (bonds kept) |
| `Holding` | `now − bootTime ≥ PAIRING_RESET_HOLD_MS` | emit `ClearBonds`; force status pattern `FastBlink` | `Fired` |

The gesture never emits key events. The channels are already in `WaitRelease` (§2).

## 8. HID command (core → `hid` task)

| Field | Type | Values |
|---|---|---|
| `op` | enum | `KeyDown`, `KeyUp`, `ReleaseAll`, `ClearBonds`, `Wake` |
| `key` | uint8 | 0x1E / 0x1F (key ops only) |
| `mode` | enum | `Single`, `Double` (for the log) |
| `tCore` | ms | core tick time at emission (for the log and NFR-02 checks) |

Carried by a FreeRTOS queue of length 32 *(device side)*. On overflow the command is dropped
and an ERROR is logged. This should never happen: the worst case is 4 commands per sequence.

## 9. Log record *(device side)*: FR-60

A fixed-size line in a single-consumer ring buffer. Format: [contracts/serial-log.md](contracts/serial-log.md).

## 10. Configuration: NFR-07

Compile-time constants only. Full list: [contracts/config.md](contracts/config.md).
