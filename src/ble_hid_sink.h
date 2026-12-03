// Device side of kp::HidSink: the core posts commands to a FreeRTOS queue, and the `hid` task
// is the only code that calls the HID library after setup() (research R7).
#pragma once

#include <cstdint>

#include "interfaces.h"

class HijelHID_BLEKeyboard;

namespace dk {

// data-model.md §8.
enum class HidOp : uint8_t { KeyDown, KeyUp, ReleaseAll, ClearBonds, Wake };

struct HidCommand {
    HidOp op;
    kp::Key key;    // key ops only
    kp::Mode mode;  // for the log
    kp::Ms tCore;   // core tick time at emission (NFR-01, NFR-02 evidence)
};

// FR-42: creates the command queue before the input task starts, so the core can post
// before the BLE stack is up. Returns false if the queue could not be allocated.
bool hidQueueCreate();

// Posts to the queue with timeout 0 and never blocks (NFR-03). On overflow the command is
// dropped and `E SYS hid_queue_overflow` is logged.
class QueueHidSink : public kp::HidSink {
public:
    explicit QueueHidSink(const kp::Clock& clock) : clock_(clock) {}
    void keyDown(kp::Key k, kp::Mode m) override;
    void keyUp(kp::Key k, kp::Mode m) override;
    void releaseAll() override;
    void clearBonds() override;
    void wake() override;

private:
    void post(HidOp op, kp::Key k, kp::Mode m);
    const kp::Clock& clock_;
};

// Starts the `hid` task (priority 6, core 1). Call after kb.begin().
void hidTaskStart(HijelHID_BLEKeyboard& kb);

// FR-43: link state published by the `hid` task. `Waiting` until its first update, because
// the input task runs before the BLE stack is up.
kp::LinkState getLinkState();

}  // namespace dk
