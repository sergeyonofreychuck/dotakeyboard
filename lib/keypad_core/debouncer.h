// Debounced input: FR-50, FR-51, FR-52 (data-model.md §1).
#pragma once

#include "interfaces.h"

namespace kp {

enum class Edge : uint8_t { None, Pressed, Released };

// One per input. `raw` is already converted to "active" (pin LOW -> true, FR-50).
class Debouncer {
public:
    explicit Debouncer(Ms debounceMs) : debounce_(debounceMs) {}

    // Call every tick. Returns the debounced edge confirmed on this tick, if any.
    Edge update(bool raw, Ms now);

    bool stable() const { return stable_; }
    // True only on the tick a new press candidate first appears (research R9).
    bool rawPressStarted() const { return rawPressStarted_; }

private:
    Ms debounce_;
    bool initialised_ = false;
    bool stable_ = false;
    bool hasCandidate_ = false;  // the candidate is always !stable_
    Ms candidateSince_ = 0;
    bool rawPressStarted_ = false;
};

}  // namespace kp
