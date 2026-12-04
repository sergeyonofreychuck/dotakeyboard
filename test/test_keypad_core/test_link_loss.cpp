// Link-loss tests (NFR-08): FR-07, FR-22, FR-36, FR-37; D21; data-model.md §2 "link lost", §5.
#include <unity.h>

#include "harness.h"

using namespace fake;
using kp::Key;
using kp::LinkState;
using kp::Mode;

namespace {

// Starts a double-tap sequence on key 1 (confirmed at t = 125, gap GAP = 75, hold 25) and runs
// to `until`: tap 1 down 125, up 150; tap 2 down 200, up 225.
void startSequence(Harness& h, Ms until) {
    h.in.sw[0] = true;
    h.rnd.push(rawForGap(GAP));
    h.runUntil(100);
    h.in.btn[0] = true;
    h.runUntil(until);
}

// Link lost at `lossAt` during a sequence, button held, then released and pressed again.
void checkLossDuringSequence(Ms lossAt, std::size_t callsBeforeLoss) {
    Harness h;
    startSequence(h, lossAt);
    TEST_ASSERT_EQUAL_size_t(callsBeforeLoss, h.sink.calls.size());
    h.link = LinkState::Waiting;
    h.runUntil(1000);
    // FR-36, FR-07: exactly one releaseAll and nothing more from that sequence.
    TEST_ASSERT_EQUAL_size_t(callsBeforeLoss + 1, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.last().op == Op::ReleaseAll);
    TEST_ASSERT_EQUAL_UINT32(lossAt, h.sink.last().t);

    // Still held when the link comes back: nothing until released and pressed again.
    h.link = LinkState::Ready;
    h.runUntil(1500);
    TEST_ASSERT_EQUAL_size_t(callsBeforeLoss + 1, h.sink.calls.size());
    h.rnd.push(rawForGap(GAP));
    h.in.btn[0] = false;
    h.runUntil(1600);
    h.in.btn[0] = true;
    h.runUntil(1600 + DEB + 1);  // just after the new (double-tap) press is confirmed
    TEST_ASSERT_EQUAL_size_t(callsBeforeLoss + 2, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.last().op == Op::Down);
    TEST_ASSERT_EQUAL_UINT32(1600 + DEB, h.sink.last().t);
}

// FR-36: loss in Gap, Tap1Down and Tap2Down.
void test_loss_during_gap() { checkLossDuringSequence(175, 2); }
void test_loss_during_tap1() { checkLossDuringSequence(140, 1); }
void test_loss_during_tap2() { checkLossDuringSequence(125 + GAP + 15, 3); }

// FR-36, FR-37: link lost while a sequence start is deferred: one releaseAll, no key-down
// for that press; the held button must be released and pressed again.
void test_loss_during_deferral() {
    Harness h;
    startSequence(h, 130);  // first sequence 125 .. 225, button held from raw 100
    h.in.btn[0] = false;    // release confirmed 155
    const Ms e = 125 + GAP + HOLD;
    h.runUntil(e - DEB);
    h.in.btn[0] = true;  // press confirmed at e: deferred until e + REPEAT
    h.runUntil(e + 10);
    h.link = LinkState::Waiting;
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(5, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.last().op == Op::ReleaseAll);
    TEST_ASSERT_EQUAL_UINT32(e + 10, h.sink.last().t);
    h.link = LinkState::Ready;
    h.runUntil(1500);  // still held: nothing
    TEST_ASSERT_EQUAL_size_t(5, h.sink.calls.size());
    h.rnd.push(rawForGap(GAP));
    h.in.btn[0] = false;
    h.runUntil(1600);
    h.in.btn[0] = true;
    h.runUntil(1600 + DEB + 1);
    TEST_ASSERT_EQUAL_size_t(6, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.last().op == Op::Down);
    TEST_ASSERT_EQUAL_UINT32(1600 + DEB, h.sink.last().t);
}

// FR-07 (mirrors AT-13): single tap sent, button still held, link lost, link back, still
// held: no key-down; the next press gives one tap (D21).
void test_loss_with_single_key_held() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;  // tap 125 / 150
    h.runUntil(500);
    h.link = LinkState::Waiting;
    h.runUntil(1000);
    h.link = LinkState::Ready;
    h.runUntil(2000);
    TEST_ASSERT_EQUAL_size_t(3, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.calls[0].op == Op::Down);
    TEST_ASSERT_TRUE(h.sink.calls[1].op == Op::Up);
    TEST_ASSERT_EQUAL_UINT32(125 + HOLD, h.sink.calls[1].t);
    TEST_ASSERT_TRUE(h.sink.calls[2].op == Op::ReleaseAll);
    TEST_ASSERT_EQUAL_UINT32(500, h.sink.calls[2].t);
    h.in.btn[0] = false;  // release sends nothing
    h.runUntil(2100);
    TEST_ASSERT_EQUAL_size_t(3, h.sink.calls.size());
    h.in.btn[0] = true;
    h.runUntil(2200);
    TEST_ASSERT_EQUAL_size_t(5, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.calls[3].op == Op::Down);
    TEST_ASSERT_TRUE(h.sink.calls[3].mode == Mode::Single);
    TEST_ASSERT_EQUAL_UINT32(2100 + DEB, h.sink.calls[3].t);
    TEST_ASSERT_TRUE(h.sink.calls[4].op == Op::Up);
    TEST_ASSERT_EQUAL_UINT32(2100 + DEB + HOLD, h.sink.calls[4].t);
}

// After a cancel: button held until 1500, released, pressed at raw 1600 -> one new tap.
void expectNewTapAfterLoss(Harness& h, std::size_t callsBefore) {
    h.link = LinkState::Ready;
    h.runUntil(1500);  // still held: nothing
    TEST_ASSERT_EQUAL_size_t(callsBefore, h.sink.calls.size());
    h.in.btn[0] = false;
    h.runUntil(1600);
    h.in.btn[0] = true;
    h.runUntil(1700);
    TEST_ASSERT_EQUAL_size_t(callsBefore + 2, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.calls[callsBefore].op == Op::Down);
    TEST_ASSERT_TRUE(h.sink.calls[callsBefore].mode == Mode::Single);
    TEST_ASSERT_EQUAL_UINT32(1600 + DEB, h.sink.calls[callsBefore].t);
}

// FR-22, FR-36: link lost during a single tap -> one releaseAll, no key-up from the tap.
void test_loss_during_single_tap() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;  // key-down at 125
    h.runUntil(140);
    h.link = LinkState::Waiting;
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.calls[0].op == Op::Down);
    TEST_ASSERT_TRUE(h.sink.calls[1].op == Op::ReleaseAll);
    TEST_ASSERT_EQUAL_UINT32(140, h.sink.calls[1].t);
    expectNewTapAfterLoss(h, 2);
}

// FR-22, FR-36, FR-37: link lost while a single tap is deferred -> one releaseAll and no
// key-down for that press.
void test_loss_during_deferred_single_tap() {
    Harness h;
    h.runUntil(100);
    h.in.btn[0] = true;   // tap 125 / 150
    h.runUntil(126);
    h.in.btn[0] = false;  // confirmed 151
    h.runUntil(152);
    h.in.btn[0] = true;   // confirmed 177: deferred to 200
    h.runUntil(190);
    h.link = LinkState::Waiting;
    h.runUntil(1000);
    TEST_ASSERT_EQUAL_size_t(3, h.sink.calls.size());
    TEST_ASSERT_TRUE(h.sink.calls[0].op == Op::Down);
    TEST_ASSERT_TRUE(h.sink.calls[1].op == Op::Up);
    TEST_ASSERT_TRUE(h.sink.calls[2].op == Op::ReleaseAll);
    TEST_ASSERT_EQUAL_UINT32(190, h.sink.calls[2].t);
    expectNewTapAfterLoss(h, 3);
}

// Ready -> Pairing also counts as a link loss.
void test_ready_to_pairing_is_loss() {
    Harness h;
    h.runUntil(100);
    h.link = LinkState::Pairing;
    h.runUntil(200);
    TEST_ASSERT_EQUAL_size_t(1, h.sink.count(Op::ReleaseAll));
}

// Waiting <-> Pairing is not a link loss.
void test_waiting_pairing_changes_are_not_loss() {
    Harness h;
    h.link = LinkState::Waiting;
    h.runUntil(100);
    h.link = LinkState::Pairing;
    h.runUntil(200);
    h.link = LinkState::Waiting;
    h.runUntil(300);
    TEST_ASSERT_EQUAL_size_t(0, h.sink.count(Op::ReleaseAll));
}

// One releaseAll per Ready -> !Ready transition.
void test_two_losses_two_release_alls() {
    Harness h;
    h.runUntil(100);
    h.link = LinkState::Waiting;
    h.runUntil(200);
    h.link = LinkState::Ready;
    h.runUntil(300);
    h.link = LinkState::Waiting;
    h.runUntil(400);
    TEST_ASSERT_EQUAL_size_t(2, h.sink.count(Op::ReleaseAll));
}

}  // namespace

void run_link_loss_tests() {
    RUN_TEST(test_loss_during_gap);
    RUN_TEST(test_loss_during_tap1);
    RUN_TEST(test_loss_during_tap2);
    RUN_TEST(test_loss_during_deferral);
    RUN_TEST(test_loss_with_single_key_held);
    RUN_TEST(test_loss_during_single_tap);
    RUN_TEST(test_loss_during_deferred_single_tap);
    RUN_TEST(test_ready_to_pairing_is_loss);
    RUN_TEST(test_waiting_pairing_changes_are_not_loss);
    RUN_TEST(test_two_losses_two_release_alls);
}
