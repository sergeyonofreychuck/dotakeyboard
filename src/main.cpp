// DotaKeypad firmware entry point (specs/001-ble-two-key-keypad, T019).
// setup() brings up outputs, inputs, the log, the input task, then BLE and the hid task.
// loop() is unused (research R7). No Wi-Fi (NFR-11).
#include <Arduino.h>
#include <esp_mac.h>

#include "HijelHID_BLEKeyboard.h"
#include "ble_hid_sink.h"
#include "config.h"
#include "input_task.h"
#include "keypad.h"
#include "log.h"
#include "radio.h"

void setup() {
    // 1. NFR-12: full CPU speed, read back below (research R5).
    setCpuFrequencyMhz(cfg::CPU_FREQ_MHZ);

    // 2. FR-42: every LED output defined and off before anything else is visible.
    for (uint8_t pin : {cfg::PIN_LED_DOUBLE_1, cfg::PIN_LED_DOUBLE_2, cfg::PIN_LED_STATUS,
                        cfg::PIN_LED_BOARD}) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }

    // 3. FR-50: buttons and switches short to GND, internal pull-ups.
    for (uint8_t pin :
         {cfg::PIN_BTN_1, cfg::PIN_BTN_2, cfg::PIN_SW_DOUBLE_1, cfg::PIN_SW_DOUBLE_2}) {
        pinMode(pin, INPUT_PULLUP);
    }

    // 4. FR-60: non-blocking log.
    dk::logBegin();

    // 5. FR-60 boot banner; research R5 CPU readback. The BLE address is the factory
    // Bluetooth MAC from eFuse, readable before the stack starts. The chip revision is
    // reported by the framework as major * 100 + minor (301 = v3.1).
    const uint32_t cpu = getCpuFrequencyMhz();
    const unsigned rev = ESP.getChipRevision();
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_BT);
    dk::logf(dk::Lvl::I, "BOOT", millis(),
             "fw=%s chip=%s rev=%u.%u cpu=%luMHz mac=%02x:%02x:%02x:%02x:%02x:%02x",
             cfg::FW_VERSION, ESP.getChipModel(), rev / 100, rev % 100,
             static_cast<unsigned long>(cpu), mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    if (cpu != cfg::CPU_FREQ_MHZ) {
        dk::logf(dk::Lvl::E, "BOOT", millis(), "cpu=%luMHz expected=%luMHz",
                 static_cast<unsigned long>(cpu), static_cast<unsigned long>(cfg::CPU_FREQ_MHZ));
    }

    // 6. FR-42, AT-12: the input task starts before BLE, so the mode LEDs follow the switches
    // within a few ms of boot. Commands posted before the hid task runs wait in the queue and
    // are then dropped as not ready (FR-06).
    if (!dk::hidQueueCreate()) {
        dk::logf(dk::Lvl::E, "SYS", millis(), "hid_queue_create_failed");
    }
    static dk::MillisClock clock;
    static dk::EspRandom random;  // FR-32
    static dk::QueueHidSink sink(clock);
    static dk::LogEventLog eventLog(clock);
    static const kp::Timing timing{
        cfg::DEBOUNCE_MS,          // FR-51
        cfg::TAP_HOLD_MS,          // FR-31
        cfg::DOUBLE_GAP_MIN_MS,    // FR-32
        cfg::DOUBLE_GAP_MAX_MS,    // FR-32
        cfg::DOUBLE_REPEAT_GAP_MS,  // FR-37
        cfg::PAIRING_RESET_HOLD_MS,  // FR-08
        cfg::STATUS_FAST_HALF_MS,  // FR-43
        cfg::STATUS_SLOW_HALF_MS,  // FR-43
        cfg::WAKE_ON_RAW_PRESS,    // research R9
    };
    static kp::Keypad keypad(timing, clock, random, sink, eventLog);
    dk::inputTaskStart(keypad);

    // 7. FR-01, FR-02: BLE HID keyboard "DotaKeypad" by "DIY", battery 100 %.
    // NFR-06: bonds live in NVS and begin() advertises with no timeout, so a paired host
    // reconnects after a power cycle with no user action.
    static HijelHID_BLEKeyboard kb(cfg::DEVICE_NAME, cfg::MANUFACTURER, 100);
    kb.setLogLevel(HIDLogLevel::Off);             // research R12: the library prints synchronously
    kb.setSecurityMode(HIDSecurity::JustWorks);  // FR-03
    dk::radioPreBegin(kb);  // FR-05, FR-09, NFR-12 (T039)
    kb.begin();
    dk::radioPostBegin();   // FR-05 TX readback, NFR-12 modem sleep (T039)

    // 8. (The BLE address is in the boot banner, step 5.)
    // 9. Research R7: the hid task is the only caller of the library from here on.
    dk::hidTaskStart(kb);
}

void loop() {
    vTaskDelete(nullptr);  // research R7: loop() is unused
}
