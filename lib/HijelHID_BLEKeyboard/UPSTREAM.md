# Vendored library: HijelHID_BLEKeyboard

| Item | Value |
|---|---|
| Upstream | https://github.com/HijelHub/HijelHID_BLEKeyboard |
| Tag | `0.6.0` |
| Commit | `920dab58a458165cfcec21ce9dbb3f43ee0a2f1c` |
| Commit date | 2026-11-04 |
| Copied | `src/`, `library.properties`, `LICENSE` (unmodified at vendoring time) |
| License | Apache-2.0 (see `LICENSE`) |

## Why vendored

The unmodified library slows the link when idle, falls back to a 15 ms interval, blocks
50–100 ms in the key path and transmits at +6 dBm instead of +9 dBm. Each of those breaks a
MUST (research R1; NFR-04, FR-05, FR-09, NFR-01, NFR-02, NFR-12). Vendoring keeps every change
reviewable in this repository as a patch against the exact upstream commit above, which also
pins the version (NFR-10).

Every change in `src/` is marked with a `// DOTAKEYPAD Pn` comment. The `.patch` files in
`patches/` apply, in table order, to a clean checkout of the commit above with `git apply`
(from the checkout's root, paths `src/…`) and reproduce `src/` exactly.

## Patches

| Patch | File | Requirement | Summary |
|---|---|---|---|
| P1 | `patches/P1-no-idle-power-saving.patch` | NFR-04, NFR-12 | Idle callout never created; `_ConnState::Idle`, the idle conn-param request and the 100 ms wake delay are unreachable. |
| P4 | `patches/P4-nonblocking-priming.patch` | NFR-01, NFR-02 | `_sendKeyReport()` no longer sends the all-zero prime report or blocks with `delay(50)`. New public `wakeLink()` re-sends the current report once, without delay, if no report went out for `HID_WINDOWS_PRIME_MS`. |
| P2 | `patches/P2-fast-link-policy.patch` | FR-09, NFR-03 | New `setLinkPolicy(interval, latency, timeout, maxRetries)`; only these values are ever requested. `_checkActiveApplied()` (key-event link check, 100 ms first-key wake, 15 ms and "last good" fallbacks) is removed; key paths no longer touch the link. Requests once after authentication, then re-requests from `onConnParamsUpdate` while the link is slower than the policy, at most `maxRetries` per connection. |
| P3 | `patches/P3-conn-params-callback.patch` | FR-60, FR-09 | New `setConnParamsCallback(fn(interval, latency, timeout, retry))`, called on the NimBLE host task at connect, after authentication and on every update; `retry` is the re-request that update triggers (0 = none). |
| P5 | `patches/P5-radio-maximum.patch` | FR-05, NFR-12 | New `setTxPowerLevel(esp_power_level_t)` applies the level to ADV, SCAN and DEFAULT with `setPowerLevel()`; `setTxPower()` fixed the same way (it passed an enum to the dBm API: +6 dBm instead of +9). New `setAdvertisingInterval(min, max)`; advertised preferred connection interval = the `setLinkPolicy()` interval. |
| P6 | `patches/P6-notify-connected-host.patch` | NFR-01 | Reports are notified to the authenticated host's handle only (`notify(_connHandle)`). The handle-less `notify()` runs `ble_gatts_chr_updated()`, which writes a CCCD "value changed" flag to NVS for every bonded host that is not connected: a 4–9 ms flash write inside the first key report after each connection. |
