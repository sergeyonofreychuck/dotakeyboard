// Double-tap gap draw: FR-32 (research R8).
#include "gap_source.h"

namespace kp {

Ms GapSource::draw() {
    // FR-32: rejection sampling, so there is no modulo bias. Values at or above the largest
    // multiple of `range` that fits in 2^32 are discarded and drawn again.
    const uint64_t range = static_cast<uint64_t>(max_ - min_) + 1;
    const uint64_t span = uint64_t{1} << 32;
    const uint64_t limit = span - (span % range);
    uint64_t r;
    do {
        r = random_.next();
    } while (r >= limit);
    return min_ + static_cast<Ms>(r % range);
}

}  // namespace kp
