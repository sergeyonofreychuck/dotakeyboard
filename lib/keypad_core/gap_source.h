// Double-tap gap draw: FR-32 (data-model.md §3, research R8).
#pragma once

#include "interfaces.h"

namespace kp {

// Uniform integer in [min, max] inclusive, drawn fresh for every sequence.
class GapSource {
public:
    GapSource(Random& random, Ms min, Ms max) : random_(random), min_(min), max_(max) {}
    Ms draw();

private:
    Random& random_;
    Ms min_;
    Ms max_;
};

}  // namespace kp
