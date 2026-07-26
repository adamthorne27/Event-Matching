#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "matching_engine/order_book.h"
#include "replay_artifact.h"

using namespace matching_engine;

namespace {

std::vector<Event> make_fixed_lifecycle_events() {
  std::vector<Event> events;
  events.reserve(500);
  Sequence sequence = 1;

  for (std::uint64_t cycle = 0; cycle < 50; ++cycle) {
    const OrderId first_buy = cycle * 10U + 1U;
    const OrderId second_buy = cycle * 10U + 2U;
    const OrderId sell = cycle * 10U + 3U;
    const OrderId taker = cycle * 10U + 4U;

    events.push_back(Event::add(sequence++, first_buy, Side::Buy, 103, 10));
    events.push_back(Event::add(sequence++, second_buy, Side::Buy, 103, 5));
    events.push_back(Event::modify(sequence++, first_buy, 103, 8));
    events.push_back(Event::execute(sequence++, second_buy, 2));
    events.push_back(Event::modify(sequence++, second_buy, 102, 4));
    events.push_back(Event::cancel(sequence++, first_buy));
    events.push_back(Event::add(sequence++, sell, Side::Sell, 107, 6));
    events.push_back(Event::modify(sequence++, sell, 107, 8));
    events.push_back(Event::add(sequence++, taker, Side::Buy, 108, 3));
    events.push_back(Event::execute(sequence++, sell, 5));
  }

  return events;
}

}  // namespace

TEST(OrderBookInvariantTest, EmptyBookHasCoherentStatsAndInvariants) {
  OrderBook book{{100, 110, 8}};

  const InvariantResult invariant = book.check_invariants();
  EXPECT_TRUE(invariant.ok) << "invariant=" << invariant.invariant
                            << " expected=" << invariant.expected
                            << " observed=" << invariant.observed;
  const BookStats stats = book.stats();
  EXPECT_EQ(stats.live_orders, 0U);
  EXPECT_EQ(stats.free_slots, 8U);
  EXPECT_EQ(stats.indexed_orders, 0U);
}

TEST(OrderBookInvariantTest, FixedFiveHundredEventLifecycleStaysValid) {
  constexpr std::size_t kMaxOrders = 128;
  constexpr std::uint64_t kSeed = 0;
  const std::vector<Event> events = make_fixed_lifecycle_events();
  ASSERT_EQ(events.size(), 500U);
  const test_support::ReplayArtifact artifact =
      test_support::persist_replay_artifact(
          "order-book-invariant-fixed-lifecycle", kSeed, events,
          "OrderBookInvariantTest.FixedFiveHundredEventLifecycleStaysValid");
  ASSERT_TRUE(std::filesystem::is_regular_file(artifact.input_path));
  OrderBook book{{100, 110, static_cast<std::uint32_t>(kMaxOrders)}};

  for (std::size_t event_index = 0; event_index < events.size();
       ++event_index) {
    SCOPED_TRACE(test_support::failure_context(kSeed, event_index,
                                               artifact));
    const ApplyOutcome outcome = book.apply(events[event_index]);
    ASSERT_EQ(outcome.code, ApplyCode::Applied);

    const InvariantResult invariant = book.check_invariants();
    EXPECT_TRUE(invariant.ok) << "seed=" << kSeed
                              << " event_index=" << event_index
                              << " invariant=" << invariant.invariant
                              << " expected=" << invariant.expected
                              << " observed=" << invariant.observed;
    const BookStats stats = book.stats();
    EXPECT_EQ(stats.live_orders + stats.free_slots, kMaxOrders);
    EXPECT_EQ(stats.live_orders, stats.indexed_orders);
  }
}
