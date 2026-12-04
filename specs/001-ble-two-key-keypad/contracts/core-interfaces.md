# Contract: `keypad_core` interfaces

**Covers**: NFR-08, Constitution Principle II. **Consumers**: `src/main.cpp`,
`src/ble_hid_sink.*`, `test/test_keypad_core/`.

`lib/keypad_core/` includes only the C++ standard library (`<cstdint>`, `<array>`, …). No
`Arduino.h`, FreeRTOS, ESP-IDF or NimBLE header may appear in it. The native build enforces
this, because none of those headers exist there.

## Injected interfaces (`interfaces.h`)

```cpp
namespace kp {

using Ms = uint32_t;                       // wraps after ~49.7 days; all maths wrap-safe

enum class Key : uint8_t { K1 = 0x1E, K2 = 0x1F };     // FR-10 top-row usages
enum class Mode : uint8_t { Single, Double };
enum class LinkState : uint8_t { Pairing, Waiting, Ready };

struct Clock {                              // device: millis(); tests: settable fake
    virtual Ms now() const = 0;
    virtual ~Clock() = default;
};

struct Random {                             // device: esp_random(); tests: seeded/scripted
    virtual uint32_t next() = 0;            // uniform over [0, 2^32)
    virtual ~Random() = default;
};

struct HidSink {                            // device: enqueue to hid task; tests: recorder
    virtual void keyDown(Key k, Mode m) = 0;
    virtual void keyUp(Key k, Mode m) = 0;
    virtual void releaseAll() = 0;          // FR-07, FR-36
    virtual void clearBonds() = 0;          // FR-08
    virtual void wake() {}                  // research R9; default no-op
    virtual ~HidSink() = default;
};

struct EventLog {                           // device: ring buffer; tests: recorder or no-op
    virtual void switchChanged(uint8_t index, bool on) = 0;   // FR-60
    virtual void gesture(bool fired) {}     // FR-08, FR-60: bonds_cleared / aborted
    virtual ~EventLog() = default;
};

} // namespace kp
```

**Rules for implementers**
- Every `HidSink` and `EventLog` method MUST return promptly (no waiting, no I/O). On the
  device they only post to a queue or ring buffer (NFR-03).
- `HidSink` is called only from inside `Keypad::tick()`, so only from the `input` task.

## Top-level object (`keypad.h`)

```cpp
namespace kp {

struct Inputs {                             // raw pin levels already converted: true = active
    bool btn[2];                            // BTN_1, BTN_2   (LOW → true)
    bool sw[2];                             // SW_DOUBLE_1/2  (LOW → true)
};

struct Outputs {                            // levels to write: true = HIGH
    bool modeLed[2];                        // LED_DOUBLE_1/2   FR-41
    bool statusLed;                         // LED_STATUS (LED_BOARD mirrors)  FR-43
};

struct Timing {                             // filled from config.h by the caller
    Ms debounce, tapHold, gapMin, gapMax;
    Ms repeatGap;                           // FR-37: min key-up between two sequences
    Ms pairingResetHold;
    Ms fastHalfPeriod, slowHalfPeriod;
    bool wakeOnRawPress;                    // research R9 outcome
};

class Keypad {
public:
    Keypad(const Timing&, const Clock&, Random&, HidSink&, EventLog&);
    // Call every ≤ 2 ms (NFR-03). The first call is "boot" (FR-08, FR-42).
    Outputs tick(const Inputs& in, LinkState link);
};

} // namespace kp
```

**Guarantees** (each one covered by Unity tests in `test/test_keypad_core/`)

| Guarantee | Requirement |
|---|---|
| A debounced edge → the `HidSink` call happens in the same `tick()` | NFR-01 |
| Behaviour follows the state table in [data-model.md §2](../data-model.md) | FR-20–FR-37 |
| In single mode one press gives exactly one `keyDown`/`keyUp` pair with `Mode::Single`, `tapHold` apart, however long the button is held; switch changes never emit anything | FR-20, FR-21, FR-22, D21 |
| `releaseAll()` is called exactly once per `Ready → !Ready` transition | FR-07, FR-36 |
| `clearBonds()` is called at most once per boot, only after `pairingResetHold` with both buttons held from the first tick | FR-08 |
| `Outputs.modeLed[n] == debounced sw[n]` in every `LinkState` | FR-41 |
| `statusLed` pattern follows `LinkState` and the gesture | FR-43 |
| Inputs stable for less than `debounce` cause no call and no output change | FR-52 |

## Test doubles (`test/test_keypad_core/fakes.h`)

- `FakeClock`: `set(ms)`, `advance(ms)`.
- `ScriptedRandom`: returns a given sequence; `SeededRandom` (xorshift) for distribution tests.
- `RecordingSink`: a vector of `{op, key, mode, t}` for exact sequence assertions.
