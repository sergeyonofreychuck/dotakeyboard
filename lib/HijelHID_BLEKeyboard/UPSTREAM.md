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
