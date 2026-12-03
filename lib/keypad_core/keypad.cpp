// Top-level keypad logic (contracts/core-interfaces.md). NFR-03: tick() never blocks.
#include "keypad.h"

namespace kp {

Keypad::Keypad(const Timing& timing, const Clock& clock, Random& random, HidSink& sink,
               EventLog& log)
    : timing_(timing),
      clock_(clock),
      random_(random),
      sink_(sink),
      log_(log),
      btn_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      sw_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      ch_{KeyChannel(Key::K1, sink), KeyChannel(Key::K2, sink)} {}  // FR-10, FR-11

Outputs Keypad::tick(const Inputs& in, LinkState link) {
    const Ms now = clock_.now();
    (void)link;
    (void)random_;
    (void)log_;  // timing_, random_, sink_, log_ used from T033/T038/T047
    (void)timing_;
    (void)sink_;

    Edge btnEdge[2];
    for (int n = 0; n < 2; ++n) {
        btnEdge[n] = btn_[n].update(in.btn[n], now);
        sw_[n].update(in.sw[n], now);
    }

    if (!booted_) {
        booted_ = true;
        // FR-08: a button pressed at the first sample is ignored until released.
        for (int n = 0; n < 2; ++n) ch_[n].onBoot(btn_[n].stable());
        return Outputs{{false, false}, false};
    }

    // FR-11, FR-20: each button drives its own channel. Single mode until T033.
    for (int n = 0; n < 2; ++n) ch_[n].step(btnEdge[n], Mode::Single, now);

    return Outputs{{false, false}, false};
}

}  // namespace kp
