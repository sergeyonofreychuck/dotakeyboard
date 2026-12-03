# Contract: BLE HID device (what hosts see)

**Covers**: FR-01–FR-10, NFR-04, NFR-11, NFR-12. **Consumers**: Windows 10/11, Linux (BlueZ).

| Item | Value | Source |
|---|---|---|
| Transport | BLE only, HID over GATT. Wi-Fi off, no Bluetooth Classic | FR-01, NFR-11 |
| Advertised name | `DotaKeypad` (scan response, ≤ 29 chars) | FR-02 |
| Manufacturer (DIS 0x2A29) | `DIY` | FR-02 |
| Appearance | Keyboard (0x03C1) | library default |
| Advertised services | HID (0x1812), Battery (0x180F) | library default |
| Advertising | continuous while not connected, no timeout; interval 20–30 ms | NFR-12 (P5) |
| Preferred conn. params (AD) | 7.5 ms – 7.5 ms | P5 |
| Security | LE Secure Connections, bonding, "Just Works" (IO cap NoInputNoOutput) | FR-03 |
| Bond storage | NVS; survives reset/power cycle | FR-03 |
| TX power | +9 dBm (`ESP_PWR_LVL_P9`) for ADV, SCAN, DEFAULT (covers all connections); never lowered | FR-05 (P5) |
| Connection-parameter requests | interval 6–6 (7.5 ms), latency 0, timeout 300 (3000 ms): after authentication, and again on each update that is slower (≤ 3 per connection). Never anything slower. A different supervision timeout alone is logged, not re-requested | FR-09 (P2) |
| Keyboard input report | 8 bytes: modifier (always 0), reserved, 6 key slots | FR-10 |
| Key usages | 0x1E (`1`/`!`), 0x1F (`2`/`@`); both may be down together | FR-10, FR-11 |
| Reports sent | only while authenticated; never fake or "keep-alive" reports | FR-06, NFR-04 |
| Reconnect | bonded host reconnects without user action; advertising restarts on disconnect | FR-04, NFR-06 |
| Bond reset | both buttons held 3 s at power-up → all bonds deleted, pairing mode | FR-08 |

**Host-side notes**
- Windows caches the HID descriptor and name. After changing either, remove the device in
  Settings and pair again (requirements §7.3).
- Linux: `bluetoothctl` → `scan on`, `pair <MAC>`, `trust <MAC>`, `connect <MAC>` (AT-02).
