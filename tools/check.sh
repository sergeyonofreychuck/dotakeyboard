#!/bin/sh
# Static compliance checks (quickstart.md §5, T053). Run from anywhere; exits non-zero on
# the first failure. Part of the merge gates with `pio test -e native` and
# `pio run -e esp32dev` (Constitution workflow gate 4).
set -u
cd "$(dirname "$0")/.." || exit 2

fail() { echo "FAIL: $*" >&2; exit 1; }
ok() { echo "ok:   $*"; }

# NFR-12: no power-saving APIs anywhere in project code.
if grep -rnE 'esp_pm_configure|esp_light_sleep_start|esp_deep_sleep_start|beforeSleep|afterWake|setAfterWake' \
    src lib/keypad_core include; then
    fail "NFR-12: power-saving API used (lines above)"
fi
ok "NFR-12 no power-saving APIs"

# NFR-03 / research R1: no blocking calls in the core or the input path.
if grep -rnE '\bdelay\(|\.tap\(|\.print\(' lib/keypad_core src/input_task.cpp; then
    fail "NFR-03: blocking call in the core or input path (lines above)"
fi
ok "NFR-03 no delay/tap/print in core or input task"

# Constitution II: the core is hardware-free.
if grep -rnE '#include *[<"](Arduino|freertos|esp_|NimBLE)' lib/keypad_core; then
    fail "Constitution II: hardware header in lib/keypad_core (lines above)"
fi
ok "Constitution II core includes only the standard library"

# NFR-11: no Wi-Fi.
if grep -rn 'WiFi' src include; then
    fail "NFR-11: Wi-Fi referenced (lines above)"
fi
ok "NFR-11 no Wi-Fi"

# NFR-07: no numeric GPIO literals in src (pins come from include/config.h).
if grep -rnE 'pinMode\( *[0-9]|digital(Read|Write)\( *[0-9]' src; then
    fail "NFR-07: literal GPIO number in src (lines above)"
fi
ok "NFR-07 no literal GPIO numbers"

# NFR-12 / Constitution IV: modem sleep compiled out (research R4, spike S3). The framework
# header the esp32dev build compiles against (flash mode dio) must not define it, and any
# generated sdkconfig.<env> in the project root must say it is not set. src/radio.cpp also
# fails the build with #error if it ever comes back.
SDKH="${SDKCONFIG_H:-$HOME/.platformio/packages/framework-arduinoespressif32-libs/esp32/dio_qspi/include/sdkconfig.h}"
[ -f "$SDKH" ] || fail "NFR-12: $SDKH not found (build esp32dev first, or set SDKCONFIG_H)"
if grep -q 'define CONFIG_BTDM_CTRL_MODEM_SLEEP ' "$SDKH"; then
    fail "NFR-12: modem sleep is compiled in ($SDKH)"
fi
for f in sdkconfig.*; do
    case "$f" in sdkconfig.defaults | 'sdkconfig.*') continue ;; esac
    grep -q '^# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set' "$f" ||
        fail "NFR-12: $f does not contain '# CONFIG_BTDM_CTRL_MODEM_SLEEP is not set'"
done
ok "NFR-12 modem sleep compiled out"

# Constitution I: every requirement ID in spec.md is traceable in code, tests, tools or
# platformio.ini. "FR-01" must not match inside "NFR-01", and "FR-1" not inside "FR-10".
SPEC=specs/001-ble-two-key-keypad/spec.md
WHERE="src lib/keypad_core lib/HijelHID_BLEKeyboard/src include tools test platformio.ini"
missing=""
for id in $(grep -oE '\bN?FR-[0-9]+' "$SPEC" | sort -u); do
    case "$id" in
        NFR-*) pat="$id([^0-9]|\$)" ;;
        *) pat="(^|[^N])$id([^0-9]|\$)" ;;
    esac
    # shellcheck disable=SC2086
    grep -rqE "$pat" $WHERE || missing="$missing $id"
done
[ -z "$missing" ] || fail "Constitution I: requirement IDs not referenced anywhere:$missing"
ok "Constitution I every FR/NFR ID referenced"

echo "All static checks passed."
