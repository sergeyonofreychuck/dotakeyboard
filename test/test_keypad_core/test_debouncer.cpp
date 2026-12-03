// Debouncer tests (NFR-08): FR-50, FR-51, FR-52; data-model.md §1.
#include <unity.h>

#include "config.h"
#include "debouncer.h"

using kp::Debouncer;
using kp::Edge;
using kp::Ms;

namespace {

constexpr Ms D = cfg::DEBOUNCE_MS;

// Feeds `raw` every 1 ms over [from, to); returns the number of non-None edges and the time
// of the last one.
struct Run {
    int edges = 0;
    Edge lastEdge = Edge::None;
    Ms lastT = 0;
};

Run feed(Debouncer& d, bool raw, Ms from, Ms to) {
    Run r;
    for (Ms t = from; t != to; ++t) {
        Edge e = d.update(raw, t);
        if (e != Edge::None) {
            ++r.edges;
            r.lastEdge = e;
            r.lastT = t;
        }
    }
    return r;
}

void test_first_sample_accepted_without_edge() {
    Debouncer a(D);
    TEST_ASSERT_TRUE(a.update(true, 0) == Edge::None);
    TEST_ASSERT_TRUE(a.stable());
    Debouncer b(D);
    TEST_ASSERT_TRUE(b.update(false, 0) == Edge::None);
    TEST_ASSERT_FALSE(b.stable());
}

// FR-51: a change stable for DEBOUNCE_MS gives exactly one edge, on the tick D ms after it.
void test_stable_change_gives_one_edge_after_debounce() {
    Debouncer d(D);
    d.update(false, 0);
    Run r = feed(d, true, 100, 100 + D);  // ticks 100 .. 124
    TEST_ASSERT_EQUAL_INT(0, r.edges);
    TEST_ASSERT_FALSE(d.stable());
    TEST_ASSERT_TRUE(d.update(true, 100 + D) == Edge::Pressed);  // tick 125
    TEST_ASSERT_TRUE(d.stable());
    r = feed(d, true, 100 + D + 1, 1000);
    TEST_ASSERT_EQUAL_INT(0, r.edges);

    r = feed(d, false, 1000, 1100);
    TEST_ASSERT_EQUAL_INT(1, r.edges);
    TEST_ASSERT_TRUE(r.lastEdge == Edge::Released);
    TEST_ASSERT_EQUAL_UINT32(1000 + D, r.lastT);
}

// FR-52: glitches shorter than DEBOUNCE_MS leave no trace.
void test_short_glitches_ignored() {
    const Ms widths[] = {1, 10, D - 1};
    for (Ms w : widths) {
        Debouncer d(D);
        d.update(false, 0);
        Run r = feed(d, true, 50, 50 + w);
        r.edges += feed(d, false, 50 + w, 500).edges;
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, r.edges, "glitch produced an edge");
        TEST_ASSERT_FALSE(d.stable());
    }
}

// Bouncing every 3 ms for 20 ms, then stable: one edge, D ms after the last change.
void test_bounce_then_stable_gives_one_edge() {
    Debouncer d(D);
    d.update(false, 0);
    Ms t = 100;
    bool level = false;  // the stable level
    int edges = 0;
    Ms lastChange = t;
    for (; t < 120; ++t) {
        if ((t - 100) % 3 == 0) {
            level = !level;
            lastChange = t;
        }
        edges += d.update(level, t) != Edge::None;
    }
    // ends with level == true at lastChange (100, 103, ..., 118: 7 changes, last is "true")
    TEST_ASSERT_TRUE(level);
    Ms edgeAt = 0;
    for (; t < 300; ++t) {
        Edge e = d.update(true, t);
        if (e != Edge::None) {
            ++edges;
            edgeAt = t;
        }
    }
    TEST_ASSERT_EQUAL_INT(1, edges);
    TEST_ASSERT_EQUAL_UINT32(lastChange + D, edgeAt);
}

// R9: rawPressStarted() is true only on the tick a press candidate first appears.
void test_raw_press_started_flag() {
    Debouncer d(D);
    d.update(false, 0);
    TEST_ASSERT_FALSE(d.rawPressStarted());
    d.update(false, 1);
    TEST_ASSERT_FALSE(d.rawPressStarted());
    d.update(true, 2);
    TEST_ASSERT_TRUE(d.rawPressStarted());
    d.update(true, 3);
    TEST_ASSERT_FALSE(d.rawPressStarted());
    feed(d, true, 4, 100);  // becomes stable pressed
    TEST_ASSERT_TRUE(d.stable());
    d.update(false, 100);  // release candidate: not a press
    TEST_ASSERT_FALSE(d.rawPressStarted());
}

// Wrap-safe across the uint32_t millisecond wrap.
void test_wraparound() {
    Debouncer d(D);
    const Ms start = 0xFFFFFFF0u;
    d.update(false, start - 1);
    Ms edgeAt = 1;  // sentinel
    int edges = 0;
    for (Ms i = 0; i < 100; ++i) {
        Ms t = start + i;  // wraps after 16 ticks
        if (d.update(true, t) != Edge::None) {
            ++edges;
            edgeAt = t;
        }
    }
    TEST_ASSERT_EQUAL_INT(1, edges);
    TEST_ASSERT_EQUAL_UINT32(static_cast<Ms>(start + D), edgeAt);
}

}  // namespace

void run_debouncer_tests() {
    RUN_TEST(test_first_sample_accepted_without_edge);
    RUN_TEST(test_stable_change_gives_one_edge_after_debounce);
    RUN_TEST(test_short_glitches_ignored);
    RUN_TEST(test_bounce_then_stable_gives_one_edge);
    RUN_TEST(test_raw_press_started_flag);
    RUN_TEST(test_wraparound);
}
