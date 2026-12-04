// Top-level keypad logic (contracts/core-interfaces.md). NFR-03: tick() never blocks.
#include "keypad.h"

namespace kp {

Keypad::Keypad(const Timing& timing, const Clock& clock, Random& random, HidSink& sink,
               EventLog& log)
    : clock_(clock),
      sink_(sink),
      log_(log),
      btn_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      sw_{Debouncer(timing.debounce), Debouncer(timing.debounce)},
      gap_(random, timing.gapMin, timing.gapMax),  // FR-32
      ch_{KeyChannel(Key::K1, sink, gap_, timing.tapHold, timing.repeatGap),  // FR-10, FR-11, FR-37
          KeyChannel(Key::K2, sink, gap_, timing.tapHold, timing.repeatGap)},
      statusLed_(timing.fastHalfPeriod, timing.slowHalfPeriod),  // FR-43
      gesture_(timing.pairingResetHold) {}                         // FR-08

Outputs Keypad::tick(const Inputs& in, LinkState link) {
    const Ms now = clock_.now();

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
        gesture_.onBoot(btn_[0].stable(), btn_[1].stable(), now);  // FR-08
        prevLink_ = link;
        out.statusLed = statusLed_.update(link, forcePairing_, now);  // FR-43
        return out;
    }

    // FR-07, FR-36: on Ready -> (Waiting | Pairing), release everything once and cancel
    // both channels; held buttons must be released before they act again.
    if (prevLink_ == LinkState::Ready && link != LinkState::Ready) {
        sink_.releaseAll();
        for (auto& c : ch_) c.cancel();
    }
    prevLink_ = link;

    // Switches first, so a press confirmed on the same tick uses the new mode.
    for (int n = 0; n < 2; ++n) {
        if (swEdge[n] == Edge::None) continue;
        log_.switchChanged(static_cast<uint8_t>(n), sw_[n].stable());  // FR-60
        // FR-21, D21: a switch change never affects a channel; the mode is read at the
        // press edge.
    }

    // FR-31, FR-32: sequence deadlines, then this tick's button edges. The mode is the
    // debounced switch at the press edge (FR-21, FR-35).
    for (int n = 0; n < 2; ++n) {
        ch_[n].poll(now);
        ch_[n].step(btnEdge[n], sw_[n].stable() ? Mode::Double : Mode::Single, now);
    }

    // FR-08: pairing reset at power-up. The hid task clears the bonds; the status LED shows
    // pairing mode from this tick until the link next reaches Ready.
    const bool wasHolding = gesture_.state() == BootGesture::State::Holding;
    if (gesture_.step(btnEdge[0], btnEdge[1], now)) {
        sink_.clearBonds();
        log_.gesture(true);  // FR-60: GEST bonds_cleared
        forcePairing_ = true;
    } else if (wasHolding && gesture_.state() == BootGesture::State::Aborted) {
        log_.gesture(false);  // FR-60: GEST aborted
    }
    if (link == LinkState::Ready) forcePairing_ = false;

    out.statusLed = statusLed_.update(link, forcePairing_, now);  // FR-43
    return out;
}

}  // namespace kp
