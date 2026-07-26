#include <gtest/gtest.h>

#include <array>

#include "matching_engine/order_book.h"

using namespace matching_engine;

TEST(OrderBookLifecycleTest, ReduceRetainsPriorityButIncreaseLosesIt) {
  OrderBook book{{100, 110, 16}};
  std::array<Trade, 4> storage{};
  TradeBuffer trades{storage.data(), storage.size()};

  ASSERT_EQ(book.apply(Event::add(1, 1, Side::Sell, 105, 5)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 2, Side::Sell, 105, 5)).code,
            ApplyCode::Applied);
  const auto first_before = book.find_order(1);
  const auto second_before = book.find_order(2);
  ASSERT_TRUE(first_before.has_value());
  ASSERT_TRUE(second_before.has_value());

  const ApplyOutcome reduction =
      book.apply(Event::modify(3, 1, 105, 4));
  EXPECT_EQ(reduction.code, ApplyCode::Applied);
  EXPECT_EQ(reduction.executed_quantity, 0U);
  EXPECT_EQ(reduction.trade_count, 0U);
  EXPECT_EQ(reduction.remaining_quantity, 4U);
  const auto reduced = book.find_order(1);
  ASSERT_TRUE(reduced.has_value());
  EXPECT_EQ(reduced->quantity, 4U);
  EXPECT_EQ(reduced->priority, first_before->priority);

  const ApplyOutcome increase =
      book.apply(Event::modify(4, 1, 105, 6));
  EXPECT_EQ(increase.code, ApplyCode::Applied);
  EXPECT_EQ(increase.executed_quantity, 0U);
  EXPECT_EQ(increase.trade_count, 0U);
  EXPECT_EQ(increase.remaining_quantity, 6U);
  const auto increased = book.find_order(1);
  ASSERT_TRUE(increased.has_value());
  EXPECT_EQ(increased->quantity, 6U);
  EXPECT_GT(increased->priority, second_before->priority);

  const ApplyOutcome match =
      book.apply(Event::add(5, 3, Side::Buy, 105, 6), &trades);
  ASSERT_EQ(match.code, ApplyCode::Applied);
  ASSERT_EQ(trades.size(), 2U);
  EXPECT_EQ(trades[0], (Trade{5, 2, 3, 105, 5}));
  EXPECT_EQ(trades[1], (Trade{5, 1, 3, 105, 1}));
}

TEST(OrderBookLifecycleTest,
     PriceChangeActsAsAggressiveReplacementWithOriginalSide) {
  OrderBook book{{100, 110, 2}};
  std::array<Trade, 2> storage{};
  TradeBuffer trades{storage.data(), storage.size()};

  ASSERT_EQ(book.apply(Event::add(1, 10, Side::Sell, 104, 3)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 11, Side::Buy, 101, 5)).code,
            ApplyCode::Applied);
  const auto before = book.find_order(11);
  ASSERT_TRUE(before.has_value());

  const ApplyOutcome result =
      book.apply(Event::modify(3, 11, 105, 5), &trades);

  EXPECT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 3U);
  EXPECT_EQ(result.trade_count, 1U);
  EXPECT_EQ(result.remaining_quantity, 2U);
  ASSERT_EQ(trades.size(), 1U);
  EXPECT_EQ(trades[0], (Trade{3, 10, 11, 104, 3}));
  EXPECT_EQ(book.find_order(10), std::nullopt);
  const auto replacement = book.find_order(11);
  ASSERT_TRUE(replacement.has_value());
  EXPECT_EQ(replacement->side, Side::Buy);
  EXPECT_EQ(replacement->price, 105);
  EXPECT_EQ(replacement->quantity, 2U);
  EXPECT_GT(replacement->priority, before->priority);
}

TEST(OrderBookLifecycleTest,
     AggressiveModifyFullyConsumedRemovesRetainedOrderId) {
  OrderBook book{{100, 110, 2}};
  std::array<Trade, 1> storage{};
  TradeBuffer trades{storage.data(), storage.size()};

  ASSERT_EQ(book.apply(Event::add(1, 12, Side::Sell, 104, 5)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 13, Side::Buy, 101, 3)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.stats().free_slots, 0U);

  const ApplyOutcome result =
      book.apply(Event::modify(3, 13, 105, 5), &trades);

  EXPECT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 5U);
  EXPECT_EQ(result.trade_count, 1U);
  EXPECT_EQ(result.remaining_quantity, 0U);
  ASSERT_EQ(trades.size(), 1U);
  EXPECT_EQ(trades[0], (Trade{3, 12, 13, 104, 5}));
  EXPECT_EQ(book.find_order(12), std::nullopt);
  EXPECT_EQ(book.find_order(13), std::nullopt);
  const BookStats stats = book.stats();
  EXPECT_EQ(stats.live_orders, 0U);
  EXPECT_EQ(stats.free_slots, 2U);
  EXPECT_EQ(stats.indexed_orders, 0U);
  const InvariantResult invariant = book.check_invariants();
  EXPECT_TRUE(invariant.ok) << "invariant=" << invariant.invariant
                            << " expected=" << invariant.expected
                            << " observed=" << invariant.observed;
}

TEST(OrderBookLifecycleTest,
     SamePriceIncreaseRequeuesWhenBookHasNoFreeSlots) {
  OrderBook book{{100, 110, 1}};
  ASSERT_EQ(book.apply(Event::add(1, 20, Side::Sell, 105, 5)).code,
            ApplyCode::Applied);
  const auto before = book.find_order(20);
  ASSERT_TRUE(before.has_value());

  const ApplyOutcome result =
      book.apply(Event::modify(2, 20, 105, 6));

  EXPECT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.remaining_quantity, 6U);
  const auto after = book.find_order(20);
  ASSERT_TRUE(after.has_value());
  EXPECT_EQ(after->quantity, 6U);
  EXPECT_GT(after->priority, before->priority);
}

TEST(OrderBookLifecycleTest, CancelRemovesOrderAndReleasesCapacity) {
  OrderBook book{{100, 110, 1}};
  ASSERT_EQ(book.apply(Event::add(1, 30, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);

  const ApplyOutcome cancelled = book.apply(Event::cancel(2, 30));

  EXPECT_EQ(cancelled.code, ApplyCode::Applied);
  EXPECT_EQ(cancelled.executed_quantity, 0U);
  EXPECT_EQ(cancelled.trade_count, 0U);
  EXPECT_EQ(cancelled.remaining_quantity, 0U);
  EXPECT_EQ(book.find_order(30), std::nullopt);
  EXPECT_EQ(book.best_bid(), std::nullopt);
  EXPECT_EQ(book.live_orders(), 0U);
  EXPECT_EQ(book.apply(Event::add(3, 31, Side::Sell, 106, 2)).code,
            ApplyCode::Applied);
}

TEST(OrderBookLifecycleTest, ExecutePartiallyReducesAndFullyRemovesOrder) {
  OrderBook book{{100, 110, 2}};
  ASSERT_EQ(book.apply(Event::add(1, 40, Side::Sell, 105, 5)).code,
            ApplyCode::Applied);
  const auto before = book.find_order(40);
  ASSERT_TRUE(before.has_value());

  const ApplyOutcome partial = book.apply(Event::execute(2, 40, 2));

  EXPECT_EQ(partial.code, ApplyCode::Applied);
  EXPECT_EQ(partial.executed_quantity, 2U);
  EXPECT_EQ(partial.trade_count, 0U);
  EXPECT_EQ(partial.remaining_quantity, 3U);
  const auto after_partial = book.find_order(40);
  ASSERT_TRUE(after_partial.has_value());
  EXPECT_EQ(after_partial->quantity, 3U);
  EXPECT_EQ(after_partial->priority, before->priority);
  EXPECT_EQ(book.best_ask(), 105);

  const ApplyOutcome full = book.apply(Event::execute(3, 40, 3));

  EXPECT_EQ(full.code, ApplyCode::Applied);
  EXPECT_EQ(full.executed_quantity, 3U);
  EXPECT_EQ(full.trade_count, 0U);
  EXPECT_EQ(full.remaining_quantity, 0U);
  EXPECT_EQ(book.find_order(40), std::nullopt);
  EXPECT_EQ(book.best_ask(), std::nullopt);
  EXPECT_EQ(book.live_orders(), 0U);
}

TEST(OrderBookLifecycleTest, UnchangedModifyIsAcceptedNoOp) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 50, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t before = book.canonical_digest();

  const ApplyOutcome result =
      book.apply(Event::modify(2, 50, 104, 5));

  EXPECT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 0U);
  EXPECT_EQ(result.trade_count, 0U);
  EXPECT_EQ(result.remaining_quantity, 5U);
  EXPECT_EQ(book.canonical_digest(), before);
}

TEST(OrderBookLifecycleTest, InvalidOperationsDoNotMutateBook) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 60, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();
  const BookStats stats_before = book.stats();
  const auto order_before = book.find_order(60);
  ASSERT_TRUE(order_before.has_value());

  const auto expect_unchanged = [&] {
    EXPECT_EQ(book.canonical_digest(), digest_before);
    const BookStats stats_after = book.stats();
    EXPECT_EQ(stats_after.live_orders, stats_before.live_orders);
    EXPECT_EQ(stats_after.free_slots, stats_before.free_slots);
    EXPECT_EQ(stats_after.indexed_orders, stats_before.indexed_orders);
    const auto order_after = book.find_order(60);
    EXPECT_TRUE(order_after.has_value());
    if (!order_after.has_value()) {
      return;
    }
    EXPECT_EQ(order_after->id, order_before->id);
    EXPECT_EQ(order_after->side, order_before->side);
    EXPECT_EQ(order_after->price, order_before->price);
    EXPECT_EQ(order_after->quantity, order_before->quantity);
    EXPECT_EQ(order_after->priority, order_before->priority);
  };

  EXPECT_EQ(book.apply(Event::cancel(2, 99)).code,
            ApplyCode::MissingOrderId);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::modify(3, 99, 105, 8)).code,
            ApplyCode::MissingOrderId);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::modify(4, 60, 999, 8)).code,
            ApplyCode::InvalidPrice);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::modify(5, 60, 105, 0)).code,
            ApplyCode::InvalidQuantity);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::execute(6, 99, 1)).code,
            ApplyCode::MissingOrderId);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::execute(7, 60, 0)).code,
            ApplyCode::InvalidQuantity);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::execute(8, 60, 6)).code,
            ApplyCode::InvalidQuantity);
  expect_unchanged();
  EXPECT_EQ(book.apply(Event::quote(9, Side::Buy, 103, 1)).code,
            ApplyCode::Malformed);
  expect_unchanged();
}
