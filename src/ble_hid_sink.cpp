// Device side of kp::HidSink and the `hid` task (research R7; FR-06, FR-07, FR-43, FR-60).
#include "ble_hid_sink.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <esp_task_wdt.h>

#include <atomic>

#include "HijelHID_BLEKeyboard.h"
#include "log.h"
#include "radio.h"

namespace dk {
namespace {

// Queue and task parameters (T017, research R7).
constexpr UBaseType_t kQueueLen = 32;  // data-model §8: worst case is 4 commands per sequence
constexpr uint32_t kHidTaskStack = 4096;
constexpr UBaseType_t kHidTaskPrio = 6;  // above `input` (5): a posted command goes out < 1 ms
constexpr BaseType_t kHidTaskCore = 1;
constexpr uint32_t kRecvTimeoutMs = 10;  // also the link-state refresh period

// FR-10: kp::Key values are the HID usages the library expects.
static_assert(static_cast<uint8_t>(kp::Key::K1) == KEY_1, "FR-10: K1 must be usage 0x1E");
static_assert(static_cast<uint8_t>(kp::Key::K2) == KEY_2, "FR-10: K2 must be usage 0x1F");

QueueHandle_t queue = nullptr;
std::atomic<kp::LinkState> linkState{kp::LinkState::Waiting};  // FR-43: slow blink at boot

unsigned keyNumber(kp::Key k) { return k == kp::Key::K1 ? 1 : 2; }
const char* modeName(kp::Mode m) { return m == kp::Mode::Double ? "double" : "single"; }

// Tracks the library's connection flags, logs their edges (FR-60) and publishes LinkState
// (FR-43). Runs only in the `hid` task.
class LinkTracker {
public:
    // FR-08: the bond count changed without a connection edge; re-read and log it.
    void bondsChanged() { bondsChanged_ = true; }

    void update(HijelHID_BLEKeyboard& kb) {
        const bool connected = kb.isConnected();
        const bool paired = kb.isPaired();
        const bool changed =
            first_ || bondsChanged_ || connected != connected_ || paired != paired_;
        if (changed) {
            const uint32_t now = millis();
            if (connected && !connected_) logf(Lvl::I, "BLE", now, "connected");
            if (paired && !paired_) {
                logf(Lvl::I, "BLE", now, "authenticated");
                radioLogConnTx();  // FR-05: TX on the connection
            }
            if (!connected && connected_) logf(Lvl::I, "BLE", now, "disconnected");
            // Bond count only changes around connections, so it is read on edges only.
            const int bonds = NimBLEDevice::getNumBonds();
            bonded_ = bonds > 0;
            if (!connected) logf(Lvl::I, "BLE", now, "advertising bonds=%d", bonds);
            connected_ = connected;
            paired_ = paired;
            first_ = false;
            bondsChanged_ = false;
        }
        // FR-06, FR-43: Ready only once authenticated.
        const kp::LinkState s = paired_    ? kp::LinkState::Ready
                                : bonded_  ? kp::LinkState::Waiting
                                           : kp::LinkState::Pairing;
        linkState.store(s, std::memory_order_relaxed);
    }

private:
    bool first_ = true;
    bool bondsChanged_ = false;
    bool connected_ = false;
    bool paired_ = false;
    bool bonded_ = false;
};

void handle(HijelHID_BLEKeyboard& kb, LinkTracker& link, const HidCommand& c) {
    switch (c.op) {
        case HidOp::KeyDown:
        case HidOp::KeyUp: {
            const char* dir = c.op == HidOp::KeyDown ? "down" : "up";
            if (!kb.isPaired()) {
                // FR-06: no reports before authentication; commands posted at boot end here.
                logf(Lvl::I, "KEY", millis(), "%u %s dropped (not ready)", keyNumber(c.key), dir);
                return;
            }
            const uint8_t usage = static_cast<uint8_t>(c.key);
            if (c.op == HidOp::KeyDown) {
                kb.press(usage);
            } else {
                kb.release(usage);
            }
            // NFR-01: timestamp taken once the report is with the BLE stack; minus t0 is the
            // firmware latency.
            logf(Lvl::I, "KEY", millis(), "%u %s mode=%s t0=%lu", keyNumber(c.key), dir,
                 modeName(c.mode), static_cast<unsigned long>(c.tCore));
            return;
        }
        case HidOp::ReleaseAll:
            kb.releaseAll();  // FR-07; after a disconnect the library has already cleared it
            logf(Lvl::I, "KEY", millis(), "release_all reason=link_lost");
            return;
        case HidOp::ClearBonds:
            // FR-08: deletes every bond, unpairs a host that reconnected during the 3 s hold,
            // and restarts advertising (research R11). Logged here, once the bonds are gone.
            kb.clearBonds();
            logf(Lvl::I, "GEST", millis(), "bonds_cleared");  // FR-60
            link.bondsChanged();
            return;
        case HidOp::Wake:
            // TODO(T032): only if spike S5 finds first-report loss (research R9).
            return;
    }
}

void hidTask(void* arg) {
    auto& kb = *static_cast<HijelHID_BLEKeyboard*>(arg);
    esp_task_wdt_add(nullptr);  // NFR-05
    LinkTracker link;
    link.update(kb);
    for (;;) {
        HidCommand c;
        if (xQueueReceive(queue, &c, pdMS_TO_TICKS(kRecvTimeoutMs)) == pdTRUE) {
            link.update(kb);  // a connection change can arrive just before a command
            handle(kb, link, c);
        }
        link.update(kb);
        esp_task_wdt_reset();  // NFR-05
    }
}

}  // namespace

bool hidQueueCreate() {
    queue = xQueueCreate(kQueueLen, sizeof(HidCommand));
    return queue != nullptr;
}

void QueueHidSink::post(HidOp op, kp::Key k, kp::Mode m) {
    const HidCommand c{op, k, m, clock_.now()};
    if (queue == nullptr || xQueueSend(queue, &c, 0) != pdTRUE) {  // NFR-03: never wait
        logf(Lvl::E, "SYS", c.tCore, "hid_queue_overflow");
    }
}

void QueueHidSink::keyDown(kp::Key k, kp::Mode m) { post(HidOp::KeyDown, k, m); }
void QueueHidSink::keyUp(kp::Key k, kp::Mode m) { post(HidOp::KeyUp, k, m); }
void QueueHidSink::releaseAll() { post(HidOp::ReleaseAll, kp::Key::K1, kp::Mode::Single); }
void QueueHidSink::clearBonds() { post(HidOp::ClearBonds, kp::Key::K1, kp::Mode::Single); }
void QueueHidSink::wake() { post(HidOp::Wake, kp::Key::K1, kp::Mode::Single); }

void hidTaskStart(HijelHID_BLEKeyboard& kb) {
    xTaskCreatePinnedToCore(hidTask, "hid", kHidTaskStack, &kb, kHidTaskPrio, nullptr,
                            kHidTaskCore);
}

kp::LinkState getLinkState() { return linkState.load(std::memory_order_relaxed); }

}  // namespace dk
