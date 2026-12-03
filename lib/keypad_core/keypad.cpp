// Top-level keypad logic (contracts/core-interfaces.md). NFR-03: tick() never blocks.
#include "keypad.h"

namespace kp {

Keypad::Keypad(const Timing& timing, const Clock& clock, Random& random, HidSink& sink,
               EventLog& log)
    : timing_(timing),
      clock_(clock),
      sink_(sink),
      log_(log),
      btn_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      sw_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      gap_(random, timing.gapMin, timing.gapMax),  // FR-32
      ch_{KeyChannel(Key::K1, sink, gap_, timing.tapHold),  // FR-10, FR-11
          KeyChannel(Key::K2, sink, gap_, timing.tapHold)} {}

Outputs Keypad::tick(const Inputs& in, LinkState link) {
    const Ms now = clock_.now();
    (void)link;
    (void)timing_;
    (void)sink_;

    Edge btnEdge[2];
    Edge swEdge[2];
    for (int n = 0; n < 2; ++n) {
        btnEdge[n] = btn_[n].update(in.btn[n], now);
        swEdge[n] = sw_[n].update(in.sw[n], now);
    }

    Outputs out{};
    // FR-41, FR-42: mode LEDs show the debounced switches on every tick, in every link
    // state, from the first tick on.
    for (int n = 0; n < 2; ++n) out.modeLed[n] = sw_[n].stable();

    if (!booted_) {
        booted_ = true;
        // FR-08: a button pressed at the first sample is ignored until released.
        for (int n = 0; n < 2; ++n) ch_[n].onBoot(btn_[n].stable());
        return out;
    }

    // Switches first, so a press confirmed on the same tick uses the new mode.
    for (int n = 0; n < 2; ++n) {
        if (swEdge[n] == Edge::None) continue;
        log_.switchChanged(static_cast<uint8_t>(n), sw_[n].stable());  // FR-60
        if (sw_[n].stable()) ch_[n].onSwitchOn();                        // FR-21
    }

    // FR-31, FR-32: sequence deadlines, then this tick's button edges. The mode is the
    // debounced switch at the press edge (FR-21, FR-35).
    for (int n = 0; n < 2; ++n) {
        ch_[n].poll(now);
        ch_[n].step(btnEdge[n], sw_[n].stable() ? Mode::Double : Mode::Single, now);
    }

    return out;
}

}  // namespace kp
