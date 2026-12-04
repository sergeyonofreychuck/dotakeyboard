// Gap draw tests (NFR-08): FR-32 uniform integer in [DOUBLE_GAP_MIN_MS, DOUBLE_GAP_MAX_MS] (D18);
// FR-31 tap hold value (D18).
#include <unity.h>

#include <cmath>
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
constexpr uint64_t RANGE = MAX - MIN + 1;  // 51 for [50, 100] (D18)
// A raw value inside the range, so it maps without wrapping.
constexpr uint32_t MID = static_cast<uint32_t>(RANGE / 2);
// First rejected raw value: 2^32 - (2^32 mod range), computed in 64 bits.
constexpr uint64_t LIMIT = (uint64_t{1} << 32) - ((uint64_t{1} << 32) % RANGE);

// FR-32, D18: the configured limits are [50, 100] ms.
void test_gap_limits_match_fr32() {
    TEST_ASSERT_EQUAL_UINT32(50, cfg::DOUBLE_GAP_MIN_MS);
    TEST_ASSERT_EQUAL_UINT32(100, cfg::DOUBLE_GAP_MAX_MS);
}

// FR-31, D18: each tap holds the key for 25 ms, leaving it up >= 25 ms between the taps.
void test_tap_hold_matches_fr31() {
    TEST_ASSERT_EQUAL_UINT32(25, cfg::TAP_HOLD_MS);
}

void test_values_map_into_range_and_both_ends_reachable() {
    ScriptedRandom r({0, static_cast<uint32_t>(RANGE - 1), static_cast<uint32_t>(RANGE),
                      MID, static_cast<uint32_t>(LIMIT - 1)});
    GapSource g(r, MIN, MAX);
    TEST_ASSERT_EQUAL_UINT32(MIN, g.draw());        // 0 -> MIN
    TEST_ASSERT_EQUAL_UINT32(MAX, g.draw());        // RANGE - 1 -> MAX
    TEST_ASSERT_EQUAL_UINT32(MIN, g.draw());        // RANGE -> MIN (wraps)
    TEST_ASSERT_EQUAL_UINT32(MIN + MID, g.draw());  // MID -> MIN + MID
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

// Upper p = 0.001 critical value of chi-square with `dof` degrees of freedom
// (Wilson-Hilferty, z = 3.090; ~86.7 for 50 dof, ~209.3 for 150 dof).
double chi2Critical001(double dof) {
    const double a = 2.0 / (9.0 * dof);
    const double c = 1.0 - a + 3.090 * std::sqrt(a);
    return dof * c * c * c;
}

// 1000 draws per bin, all within range; chi-square over RANGE bins below the p = 0.001
// critical value for RANGE - 1 degrees of freedom.
void test_distribution_is_uniform() {
    SeededRandom r(0xC0FFEEu);
    GapSource g(r, MIN, MAX);
    std::vector<uint32_t> bins(RANGE, 0);
    const uint32_t draws = static_cast<uint32_t>(1000 * RANGE);
    for (uint32_t i = 0; i < draws; ++i) {
        Ms v = g.draw();
        if (v < MIN || v > MAX) TEST_FAIL_MESSAGE("draw out of range");
        ++bins[v - MIN];
    }
    const double expected = static_cast<double>(draws) / RANGE;
    double chi2 = 0;
    for (uint32_t b : bins) chi2 += (b - expected) * (b - expected) / expected;
    TEST_ASSERT_TRUE_MESSAGE(chi2 < chi2Critical001(static_cast<double>(RANGE - 1)),
                             "chi-square too large");
    TEST_ASSERT_TRUE(bins.front() > 0 && bins.back() > 0);
}

}  // namespace

void run_gap_source_tests() {
    RUN_TEST(test_gap_limits_match_fr32);
    RUN_TEST(test_tap_hold_matches_fr31);
    RUN_TEST(test_values_map_into_range_and_both_ends_reachable);
    RUN_TEST(test_rejected_tail_redraws);
    RUN_TEST(test_distribution_is_uniform);
}
