#include <gtest/gtest.h>

#include <array>

#include "matching_engine/order_book.h"

using namespace matching_engine;

class MatchingTest : public ::testing::Test {
 protected:
  OrderBook book{{9'900, 10'100, 128}};
  std::array<Trade, 128> storage{};
  TradeBuffer trades{storage.data(), storage.size()};
};

TEST_F(MatchingTest, BetterPriceExecutesBeforeWorsePrice) {
  ASSERT_EQ(book.apply(Event::add(1, 1, Side::Sell, 10'002, 5)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 2, Side::Sell, 10'001, 5)).code,
            ApplyCode::Applied);

  const ApplyOutcome result =
      book.apply(Event::add(3, 3, Side::Buy, 10'002, 7), &trades);

  ASSERT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 7U);
  EXPECT_EQ(result.trade_count, 2U);
  EXPECT_EQ(result.remaining_quantity, 0U);
  ASSERT_EQ(trades.size(), 2U);
  EXPECT_EQ(trades[0], (Trade{3, 2, 3, 10'001, 5}));
  EXPECT_EQ(trades[1], (Trade{3, 1, 3, 10'002, 2}));
  const auto remaining_order = book.find_order(1);
  ASSERT_TRUE(remaining_order.has_value());
  EXPECT_EQ(remaining_order->quantity, 3U);
  EXPECT_EQ(book.find_order(2), std::nullopt);
  EXPECT_EQ(book.best_ask(), 10'002);
}

TEST_F(MatchingTest, EqualPriceExecutesFifoAtMakerPrice) {
  ASSERT_EQ(book.apply(Event::add(1, 11, Side::Sell, 10'001, 2)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 12, Side::Sell, 10'001, 2)).code,
            ApplyCode::Applied);

  const ApplyOutcome result =
      book.apply(Event::add(3, 13, Side::Buy, 10'005, 3), &trades);

  ASSERT_EQ(result.code, ApplyCode::Applied);
  ASSERT_EQ(trades.size(), 2U);
  EXPECT_EQ(trades[0], (Trade{3, 11, 13, 10'001, 2}));
  EXPECT_EQ(trades[1], (Trade{3, 12, 13, 10'001, 1}));
  EXPECT_EQ(book.find_order(11), std::nullopt);
  const auto remaining_order = book.find_order(12);
  ASSERT_TRUE(remaining_order.has_value());
  EXPECT_EQ(remaining_order->quantity, 1U);
}

TEST_F(MatchingTest, UnfilledRemainderRestsAtItsLimitPrice) {
  ASSERT_EQ(book.apply(Event::add(1, 21, Side::Sell, 10'000, 2)).code,
            ApplyCode::Applied);

  const ApplyOutcome result =
      book.apply(Event::add(2, 22, Side::Buy, 10'005, 5), &trades);

  ASSERT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 2U);
  EXPECT_EQ(result.trade_count, 1U);
  EXPECT_EQ(result.remaining_quantity, 3U);
  EXPECT_EQ(trades[0], (Trade{2, 21, 22, 10'000, 2}));
  ASSERT_TRUE(book.find_order(22).has_value());
  EXPECT_EQ(book.find_order(22)->price, 10'005);
  EXPECT_EQ(book.find_order(22)->quantity, 3U);
  EXPECT_EQ(book.best_bid(), 10'005);
  EXPECT_EQ(book.best_ask(), std::nullopt);
  EXPECT_EQ(book.live_orders(), 1U);
}

TEST_F(MatchingTest, SellTakerUsesBestBidThenFifoAtMakerPrices) {
  ASSERT_EQ(book.apply(Event::add(1, 31, Side::Buy, 9'998, 2)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(2, 32, Side::Buy, 9'999, 2)).code,
            ApplyCode::Applied);
  ASSERT_EQ(book.apply(Event::add(3, 33, Side::Buy, 9'999, 2)).code,
            ApplyCode::Applied);

  const ApplyOutcome result =
      book.apply(Event::add(4, 34, Side::Sell, 9'998, 5), &trades);

  ASSERT_EQ(result.code, ApplyCode::Applied);
  EXPECT_EQ(result.executed_quantity, 5U);
  EXPECT_EQ(result.trade_count, 3U);
  EXPECT_EQ(result.remaining_quantity, 0U);
  ASSERT_EQ(trades.size(), 3U);
  EXPECT_EQ(trades[0], (Trade{4, 32, 34, 9'999, 2}));
  EXPECT_EQ(trades[1], (Trade{4, 33, 34, 9'999, 2}));
  EXPECT_EQ(trades[2], (Trade{4, 31, 34, 9'998, 1}));
  const auto remaining_order = book.find_order(31);
  ASSERT_TRUE(remaining_order.has_value());
  EXPECT_EQ(remaining_order->quantity, 1U);
  EXPECT_EQ(book.best_bid(), 9'998);
}

TEST(OrderBookRejectionTest,
     FullCapacityRejectsMarketableAddWithoutMutation) {
  OrderBook book{{100, 110, 1}};
  ASSERT_EQ(book.apply(Event::add(1, 41, Side::Sell, 105, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();
  const std::size_t live_orders_before = book.live_orders();
  const auto best_bid_before = book.best_bid();
  const auto best_ask_before = book.best_ask();
  const auto resting_before = book.find_order(41);
  ASSERT_TRUE(resting_before.has_value());

  const ApplyOutcome result =
      book.apply(Event::add(2, 42, Side::Buy, 110, 5));

  EXPECT_EQ(result.code, ApplyCode::InsufficientCapacity);
  EXPECT_EQ(book.canonical_digest(), digest_before);
  EXPECT_EQ(book.live_orders(), live_orders_before);
  EXPECT_EQ(book.best_bid(), best_bid_before);
  EXPECT_EQ(book.best_ask(), best_ask_before);
  const auto resting_after = book.find_order(41);
  ASSERT_TRUE(resting_after.has_value());
  EXPECT_EQ(resting_after->id, resting_before->id);
  EXPECT_EQ(resting_after->side, resting_before->side);
  EXPECT_EQ(resting_after->price, resting_before->price);
  EXPECT_EQ(resting_after->quantity, resting_before->quantity);
  EXPECT_EQ(resting_after->priority, resting_before->priority);
}

TEST(OrderBookRejectionTest, DuplicateIdLeavesDigestUnchanged) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 51, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();

  EXPECT_EQ(book.apply(Event::add(2, 51, Side::Sell, 106, 3)).code,
            ApplyCode::DuplicateOrderId);
  EXPECT_EQ(book.canonical_digest(), digest_before);
}

TEST(OrderBookRejectionTest, InvalidSideLeavesDigestUnchanged) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 61, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();

  EXPECT_EQ(book.apply(Event::add(2, 62, Side::None, 105, 3)).code,
            ApplyCode::InvalidSide);
  EXPECT_EQ(book.canonical_digest(), digest_before);
}

TEST(OrderBookRejectionTest, InvalidPriceLeavesDigestUnchanged) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 71, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();

  EXPECT_EQ(book.apply(Event::add(2, 72, Side::Sell, 111, 3)).code,
            ApplyCode::InvalidPrice);
  EXPECT_EQ(book.canonical_digest(), digest_before);
}

TEST(OrderBookRejectionTest, ZeroQuantityLeavesDigestUnchanged) {
  OrderBook book{{100, 110, 4}};
  ASSERT_EQ(book.apply(Event::add(1, 81, Side::Buy, 104, 5)).code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = book.canonical_digest();

  EXPECT_EQ(book.apply(Event::add(2, 82, Side::Sell, 105, 0)).code,
            ApplyCode::InvalidQuantity);
  EXPECT_EQ(book.canonical_digest(), digest_before);
}

TEST(TradeBufferTest, MarksOverflowAndCanBeReset) {
  std::array<Trade, 1> storage{};
  TradeBuffer trades{storage.data(), storage.size()};
  const Trade first{1, 2, 3, 100, 4};
  const Trade second{2, 3, 4, 101, 5};

  EXPECT_TRUE(trades.push(first));
  EXPECT_FALSE(trades.push(second));
  EXPECT_EQ(trades.size(), 1U);
  EXPECT_TRUE(trades.overflow);
  EXPECT_EQ(trades[0], first);

  trades.reset();
  EXPECT_EQ(trades.size(), 0U);
  EXPECT_FALSE(trades.overflow);
  EXPECT_TRUE(trades.push(second));
  EXPECT_EQ(trades[0], second);
}
