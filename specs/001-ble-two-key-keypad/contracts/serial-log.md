# Contract: Serial diagnostic log

**Covers**: FR-60, plus the evidence for AT-15, AT-19, AT-21 and NFR-02 (device side).
**Port**: UART0 over the USB-UART bridge, 115200 8N1. **Level**: build flag `LOG_LEVEL`
(`0`=ERROR, `1`=WARN, `2`=INFO default, `3`=DEBUG).

## Line format

```text
[<ms>] <L> <TAG> <message>
```

- `<ms>`: `millis()` at the moment the event happened (not when it was printed), padded to 9.
- `<L>`: `E` `W` `I` `D`.
- `<TAG>`: `BOOT`, `BLE`, `CONN`, `KEY`, `SW`, `GEST`, `SYS`.
- One event per line, plain ASCII, `\r\n`. Lines are complete or absent: on ring-buffer
  overflow, whole lines are dropped and a `SYS dropped=<n>` line is written as soon as space
  is free.

## Required lines

| Event | Example | Level |
|---|---|---|
| Boot banner | `[        3] I BOOT fw=0.1.0 chip=ESP32-D0WD-V3 rev=3.1 cpu=240MHz mac=24:6f:28:aa:bb:cc` | I |
| TX power readback | `[       41] I BOOT tx adv=P9 scan=P9 default=P9` | I (E if any ≠ P9) |
| Modem sleep | `[       41] I BOOT modem_sleep=off (esp_bt_sleep_disable=ESP_ERR_NOT_SUPPORTED)` | I |
| CPU mismatch | `[        3] E BOOT cpu=160MHz expected=240MHz` | E |
| Advertising | `[       45] I BLE advertising bonds=1` | I |
| Connected | `[     2310] I BLE connected` | I |
| Authenticated | `[     2391] I BLE authenticated` | I |
| Disconnected | `[    90211] I BLE disconnected` | I |
| Conn params | `[     2392] I CONN interval=7.50ms latency=0 timeout=3000ms` (at connect, after authentication, and on every update) | I (W if latency > 0 or interval > 7.5 ms) |
| Conn re-request | `[     2600] W CONN slower link, re-request 1/3` | W |
| TX on connection | `[     2392] I CONN tx=P9` | I (E if ≠ P9) |
| Key event | `[    12345] I KEY 1 down mode=double tap=1 t0=12345` | I |
| Key event | `[    12385] I KEY 1 up mode=double tap=1 t0=12385` | I |
| Key event, single tap (D21) | `[    20025] I KEY 2 down mode=single tap=1 t0=20025`, then `[    20050] I KEY 2 up mode=single tap=1 t0=20050`; nothing at the release | I |
| Key late (NFR-01) | `[    12353] W KEY 1 down late 8ms (library call 7900us)` | W |
| Key dropped | `[     1000] I KEY 1 down dropped (not ready)` | I |
| Release all | `[    90211] I KEY release_all reason=link_lost` | I |
| Switch | `[     5000] I SW 1 on` | I |
| Gesture | `[     3001] I GEST bonds_cleared` / `I GEST aborted` | I |

AT-21 also requires that **no sleep** is logged: no line may contain `sleep` except the
`modem_sleep=off` boot line.

## Producers

| Producer task | Lines |
|---|---|
| `setup()` / `hid` | `BOOT`, `BLE` |
| NimBLE host task (P3 callback) | `CONN` |
| `hid` | `KEY` (timestamp taken right after the library call returns, when the report is with the BLE stack; timestamp − `t0` is the NFR-01 latency) |
| `input` (via `EventLog`) | `SW`, `GEST` |

No producer ever waits for the UART (FR-60 "MUST NOT block the input path").
