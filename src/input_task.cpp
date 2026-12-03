// The 1 ms `input` task (research R7). NFR-03: nothing in this file blocks or prints directly;
// the HID sink posts to a queue and the event log writes to the ring buffer.
#include "input_task.h"

#include <Arduino.h>
#include <esp_random.h>
#include <esp_task_wdt.h>

#include "ble_hid_sink.h"
#include "config.h"
#include "log.h"

namespace dk {
namespace {

// Task parameters (T018, research R7).
constexpr uint32_t kInputTaskStack = 4096;
constexpr UBaseType_t kInputTaskPrio = 5;
constexpr BaseType_t kInputTaskCore = 1;

// FR-50: inputs are INPUT_PULLUP and active LOW.
bool active(uint8_t pin) { return digitalRead(pin) == LOW; }

void inputTask(void* arg) {
    auto& keypad = *static_cast<kp::Keypad*>(arg);
    esp_task_wdt_add(nullptr);  // NFR-05

    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        // NFR-03: fixed 1 ms period (cfg::INPUT_PERIOD_MS), drift-free.
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(cfg::INPUT_PERIOD_MS));

        kp::Inputs in{};
        in.btn[0] = active(cfg::PIN_BTN_1);
        in.btn[1] = active(cfg::PIN_BTN_2);
        in.sw[0] = active(cfg::PIN_SW_DOUBLE_1);
        in.sw[1] = active(cfg::PIN_SW_DOUBLE_2);

        const kp::Outputs out = keypad.tick(in, getLinkState());

        digitalWrite(cfg::PIN_LED_DOUBLE_1, out.modeLed[0] ? HIGH : LOW);  // FR-41
        digitalWrite(cfg::PIN_LED_DOUBLE_2, out.modeLed[1] ? HIGH : LOW);  // FR-41
        digitalWrite(cfg::PIN_LED_STATUS, out.statusLed ? HIGH : LOW);     // FR-43
        digitalWrite(cfg::PIN_LED_BOARD, out.statusLed ? HIGH : LOW);      // FR-43 mirror

        esp_task_wdt_reset();  // NFR-05
    }
}

}  // namespace

kp::Ms MillisClock::now() const { return millis(); }

uint32_t EspRandom::next() { return esp_random(); }  // FR-32

void LogEventLog::switchChanged(uint8_t index, bool on) {
    logf(Lvl::I, "SW", clock_.now(), "%u %s", static_cast<unsigned>(index) + 1,
         on ? "on" : "off");  // FR-60
}

void LogEventLog::gesture(bool fired) {
    // FR-08, FR-60: `I GEST bonds_cleared` comes from the hid task once kb.clearBonds() has
    // run, so a fired gesture is logged exactly once, there.
    if (!fired) logf(Lvl::I, "GEST", clock_.now(), "aborted");
}

void inputTaskStart(kp::Keypad& keypad) {
    xTaskCreatePinnedToCore(inputTask, "input", kInputTaskStack, &keypad, kInputTaskPrio,
                            nullptr, kInputTaskCore);
}

}  // namespace dk
