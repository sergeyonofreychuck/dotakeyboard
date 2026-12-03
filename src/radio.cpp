// Radio configuration and evidence logging (T039; FR-05, FR-09, FR-60, NFR-12).
#include "sdkconfig.h"

// NFR-12, Constitution IV: the build fails if custom_sdkconfig ever stops removing modem sleep.
#if defined(CONFIG_BTDM_CTRL_MODEM_SLEEP) && CONFIG_BTDM_CTRL_MODEM_SLEEP
#error "Bluetooth modem sleep is compiled in (NFR-12, Constitution IV)"
#endif

#include "radio.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <esp_bt.h>
#include <esp_err.h>

#include "HijelHID_BLEKeyboard.h"
#include "config.h"
#include "log.h"

namespace dk {
namespace {

// esp_power_level_t → "P9" style name (ESP_PWR_LVL_N12 = 0 … ESP_PWR_LVL_P9 = 7).
const char* powerName(int level) {
    static const char* const names[] = {"N12", "N9", "N6", "N3", "N0", "P3", "P6", "P9"};
    return (level >= 0 && level < 8) ? names[level] : "??";
}

// NimBLE host task (P3): format into the ring buffer only, never block (FR-60).
void onConnParams(uint16_t itvl, uint16_t latency, uint16_t timeout, uint8_t retry) {
    const uint32_t now = millis();
    // FR-09: anything slower than the policy is a warning.
    const bool slower = itvl > cfg::CONN_INTERVAL_UNITS || latency > cfg::CONN_LATENCY;
    const unsigned centiMs = static_cast<unsigned>(itvl) * 125u;  // 1.25 ms units → 0.01 ms
    logf(slower ? Lvl::W : Lvl::I, "CONN", now, "interval=%u.%02ums latency=%u timeout=%lums",
         centiMs / 100u, centiMs % 100u, static_cast<unsigned>(latency),
         static_cast<unsigned long>(timeout) * 10ul);
    if (retry > 0) {
        logf(Lvl::W, "CONN", now, "slower link, re-request %u/%u", static_cast<unsigned>(retry),
             static_cast<unsigned>(cfg::CONN_MAX_REREQUESTS));
    }
}

}  // namespace

void radioPreBegin(HijelHID_BLEKeyboard& kb) {
    kb.setTxPowerLevel(cfg::TX_POWER_LEVEL);  // FR-05: +9 dBm, never lowered
    kb.setLinkPolicy(cfg::CONN_INTERVAL_UNITS, cfg::CONN_LATENCY, cfg::CONN_TIMEOUT_UNITS,
                     cfg::CONN_MAX_REREQUESTS);  // FR-09
    kb.setAdvertisingInterval(cfg::ADV_INTERVAL_MIN_UNITS, cfg::ADV_INTERVAL_MAX_UNITS);  // NFR-12
    kb.setConnParamsCallback(onConnParams);  // FR-60
}

void radioPostBegin() {
    const uint32_t now = millis();
    // FR-05, research R6: read the power back rather than trusting the library.
    const int adv = NimBLEDevice::getPowerLevel(ESP_BLE_PWR_TYPE_ADV);
    const int scan = NimBLEDevice::getPowerLevel(ESP_BLE_PWR_TYPE_SCAN);
    const int def = NimBLEDevice::getPowerLevel(ESP_BLE_PWR_TYPE_DEFAULT);
    const int want = cfg::TX_POWER_LEVEL;
    const bool ok = adv == want && scan == want && def == want;
    logf(ok ? Lvl::I : Lvl::E, "BOOT", now, "tx adv=%s scan=%s default=%s", powerName(adv),
         powerName(scan), powerName(def));

    // NFR-12, research R4: with modem sleep compiled out this returns ESP_ERR_NOT_SUPPORTED.
    const esp_err_t e = esp_bt_sleep_disable();
    const bool expected = e == ESP_OK || e == ESP_ERR_NOT_SUPPORTED;
    logf(expected ? Lvl::I : Lvl::W, "BOOT", now, "modem_sleep=off (esp_bt_sleep_disable=%s)",
         esp_err_to_name(e));
}

void radioLogConnTx() {
    const int tx = esp_ble_tx_power_get(ESP_BLE_PWR_TYPE_CONN_HDL0);  // FR-05
    logf(tx == cfg::TX_POWER_LEVEL ? Lvl::I : Lvl::E, "CONN", millis(), "tx=%s",
         powerName(tx));
}

}  // namespace dk
