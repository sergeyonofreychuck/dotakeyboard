// Gap draw tests (NFR-08): FR-32 uniform integer in [DOUBLE_GAP_MIN_MS, DOUBLE_GAP_MAX_MS].
#include <unity.h>

#include <cstdint>
#include <vector>

#include "config.h"
#include "fakes.h"
#include "gap_source.h"

using fake::ScriptedRandom;
using fake::SeededRandom;
using kp::GapSource;
using kp::Ms;

namespace {

constexpr Ms MIN = cfg::DOUBLE_GAP_MIN_MS;
constexpr Ms MAX = cfg::DOUBLE_GAP_MAX_MS;
constexpr uint64_t RANGE = MAX - MIN + 1;  // 201
// First rejected raw value: 2^32 - (2^32 mod range), computed in 64 bits.
constexpr uint64_t LIMIT = (uint64_t{1} << 32) - ((uint64_t{1} << 32) % RANGE);

void test_values_map_into_range_and_both_ends_reachable() {
    ScriptedRandom r({0, static_cast<uint32_t>(RANGE - 1), static_cast<uint32_t>(RANGE),
                      100, static_cast<uint32_t>(LIMIT - 1)});
    GapSource g(r, MIN, MAX);
    TEST_ASSERT_EQUAL_UINT32(MIN, g.draw());        // 0 -> 200
    TEST_ASSERT_EQUAL_UINT32(MAX, g.draw());        // 200 -> 400
    TEST_ASSERT_EQUAL_UINT32(MIN, g.draw());        // 201 -> 200
    TEST_ASSERT_EQUAL_UINT32(MIN + 100, g.draw());  // 100 -> 300
    Ms last = g.draw();                              // the largest accepted value
    TEST_ASSERT_TRUE(last >= MIN && last <= MAX);
}

// The rejected tail is discarded and the next value is used (no modulo bias).
void test_rejected_tail_redraws() {
    TEST_ASSERT_EQUAL_UINT64(0xFFFFFFFFull - (0xFFFFFFFFull % RANGE), LIMIT);
    ScriptedRandom r({static_cast<uint32_t>(LIMIT), 0xFFFFFFFFu, 5});
    GapSource g(r, MIN, MAX);
    TEST_ASSERT_EQUAL_UINT32(MIN + 5, g.draw());
    TEST_ASSERT_EQUAL_size_t(3, r.pos);
}

// 201 000 draws all within range; chi-square over 201 bins below 268 (p = 0.001, 200 dof).
void test_distribution_is_uniform() {
    SeededRandom r(0xC0FFEEu);
    GapSource g(r, MIN, MAX);
    std::vector<uint32_t> bins(RANGE, 0);
    const uint32_t draws = 201000;
    for (uint32_t i = 0; i < draws; ++i) {
        Ms v = g.draw();
        if (v < MIN || v > MAX) TEST_FAIL_MESSAGE("draw out of range");
        ++bins[v - MIN];
    }
    const double expected = static_cast<double>(draws) / RANGE;
    double chi2 = 0;
    for (uint32_t b : bins) chi2 += (b - expected) * (b - expected) / expected;
    TEST_ASSERT_TRUE_MESSAGE(chi2 < 268.0, "chi-square too large");
    TEST_ASSERT_TRUE(bins.front() > 0 && bins.back() > 0);
}

}  // namespace

void run_gap_source_tests() {
    RUN_TEST(test_values_map_into_range_and_both_ends_reachable);
    RUN_TEST(test_rejected_tail_redraws);
    RUN_TEST(test_distribution_is_uniform);
}
