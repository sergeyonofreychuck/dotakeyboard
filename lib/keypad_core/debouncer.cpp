// Debounced input: FR-50, FR-51, FR-52 (data-model.md §1).
#include "debouncer.h"

namespace kp {

Edge Debouncer::update(bool raw, Ms now) {
    rawPressStarted_ = false;

    // FR-42, FR-08: the first sample after boot is accepted at once, with no edge.
    if (!initialised_) {
        initialised_ = true;
        stable_ = raw;
        hasCandidate_ = false;
        return Edge::None;
    }

    // FR-52: a sample equal to the stable state clears the candidate, so a glitch shorter
    // than the debounce time leaves no trace.
    if (raw == stable_) {
        hasCandidate_ = false;
        return Edge::None;
    }

    if (!hasCandidate_) {
        hasCandidate_ = true;
        candidateSince_ = now;
        rawPressStarted_ = raw;  // research R9: a press candidate just appeared
    }

    // FR-51: accept after DEBOUNCE_MS of stability (wrap-safe unsigned subtraction).
    if (static_cast<Ms>(now - candidateSince_) >= debounce_) {
        stable_ = raw;
        hasCandidate_ = false;
        return raw ? Edge::Pressed : Edge::Released;
    }
    return Edge::None;
}

}  // namespace kp
