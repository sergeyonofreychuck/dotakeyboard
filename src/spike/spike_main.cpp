// SPIKE ONLY — removed in T055.
//
// Library spike (requirements §7.4, Constitution workflow gate 1; research "Spike plan").
// Built only by [env:spike]. Exempt from the shared rules (it blocks and uses literals)
// because it is deleted before merge.
// Covers spike steps S1 (pair + type, FR-01, FR-03), S2 (CPU 240, NFR-12), S3 (modem sleep,
// NFR-12), S4 (TX readback, FR-05) and S6a (granted parameters while idle, NFR-04).

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <esp_bt.h>
#include <esp_err.h>

#include "HijelHID_BLEKeyboard.h"
#include "config.h"
#include "sdkconfig.h"

// S3: fails the build if modem sleep is still compiled in (NFR-12).
#if defined(CONFIG_BTDM_CTRL_MODEM_SLEEP) && CONFIG_BTDM_CTRL_MODEM_SLEEP
#error "SPIKE S3: Bluetooth modem sleep is compiled in"
#endif

static HijelHID_BLEKeyboard kb(cfg::DEVICE_NAME, cfg::MANUFACTURER, 100);

static void printTx(const char* what, esp_ble_power_type_t type) {
    Serial.printf("SPIKE tx %s=%d\n", what, (int)NimBLEDevice::getPowerLevel(type));
}

static void tap1() {
    kb.press(KEY_1);
    delay(40);
    kb.release(KEY_1);
}

void setup() {
    Serial.begin(115200);
    delay(200);

    setCpuFrequencyMhz(240);
    Serial.printf("SPIKE S2 cpu=%luMHz\n", (unsigned long)getCpuFrequencyMhz());

    pinMode(cfg::PIN_BTN_1, INPUT_PULLUP);
    pinMode(cfg::PIN_SW_DOUBLE_1, INPUT_PULLUP);

    kb.setLogLevel(HIDLogLevel::Normal);
    kb.setSecurityMode(HIDSecurity::JustWorks);
    kb.setTxPower(8);
    kb.begin();

    // S4: expected P6 (6) unpatched, which confirms the upstream unit bug (research R1/P5).
    printTx("adv", ESP_BLE_PWR_TYPE_ADV);
    printTx("scan", ESP_BLE_PWR_TYPE_SCAN);
    printTx("default", ESP_BLE_PWR_TYPE_DEFAULT);

    // S3: expected ESP_ERR_NOT_SUPPORTED when modem sleep is compiled out.
    esp_err_t e = esp_bt_sleep_disable();
    Serial.printf("SPIKE S3 esp_bt_sleep_disable=%s\n", esp_err_to_name(e));
}

void loop() {
    static uint32_t lastParams = 0;
    static bool lastRaw = true;  // pull-up: HIGH = released
    static uint32_t lastChange = 0;
    static bool stable = true;

    uint32_t now = millis();

    // S6a: granted connection parameters every 500 ms.
    if (now - lastParams >= 500) {
        lastParams = now;
        NimBLEServer* srv = NimBLEDevice::getServer();
        if (srv && srv->getConnectedCount() > 0) {
            NimBLEConnInfo ci = srv->getPeerInfo(0);
            Serial.printf("SPIKE CONN t=%lu interval=%.2fms latency=%u timeout=%ums paired=%d\n",
                          (unsigned long)now, ci.getConnInterval() * 1.25f,
                          (unsigned)ci.getConnLatency(), (unsigned)ci.getConnTimeout() * 10u,
                          (int)kb.isPaired());
        }
    }

    // S1: simple 25 ms debounce on BTN_1, falling edge types "1" (twice if SW_DOUBLE_1 ON).
    bool raw = digitalRead(cfg::PIN_BTN_1);
    if (raw != lastRaw) {
        lastRaw = raw;
        lastChange = now;
    }
    if (raw != stable && now - lastChange >= 25) {
        stable = raw;
        if (!stable) {
            Serial.printf("SPIKE KEY t=%lu\n", (unsigned long)now);
            tap1();
            if (digitalRead(cfg::PIN_SW_DOUBLE_1) == LOW) {
                delay(300 - 40);
                tap1();
            }
        }
    }
    delay(1);
}
