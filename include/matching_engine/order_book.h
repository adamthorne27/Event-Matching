#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "matching_engine/event.h"
#include "matching_engine/fixed_id_index.h"

namespace matching_engine {

struct BookConfig {
  Price min_price;
  Price max_price;
  std::uint32_t max_orders;
};

struct OrderView {
  OrderId id;
  Side side;
  Price price;
  Quantity quantity;
  std::uint64_t priority;
};

struct InvariantResult {
  bool ok{};
  std::string invariant;
  std::string expected;
  std::string observed;
};

struct BookStats {
  std::size_t live_orders{};
  std::size_t free_slots{};
  std::size_t indexed_orders{};
};

struct TradeBuffer {
  Trade* data{};
  std::size_t capacity{};
  std::size_t used{};
  bool overflow{};

  void reset() noexcept {
    used = 0;
    overflow = false;
  }

  bool push(const Trade& trade) noexcept;
  std::size_t size() const noexcept { return used; }
  const Trade& operator[](std::size_t index) const noexcept {
    return data[index];
  }
};

class OrderBook {
 public:
  explicit OrderBook(BookConfig config);

  ApplyOutcome apply(const Event& event,
                     TradeBuffer* trades = nullptr) noexcept;
  std::optional<OrderView> find_order(OrderId id) const noexcept;
  std::optional<Price> best_bid() const noexcept;
  std::optional<Price> best_ask() const noexcept;
  std::size_t live_orders() const noexcept;
  std::uint64_t canonical_digest() const noexcept;
  InvariantResult check_invariants() const;
  BookStats stats() const noexcept;

 private:
  static constexpr std::uint32_t kNoNode =
      static_cast<std::uint32_t>(-1);
  static constexpr std::size_t kNoLevel = static_cast<std::size_t>(-1);

  struct PriceLevel {
    std::uint32_t head{kNoNode};
    std::uint32_t tail{kNoNode};
    std::uint64_t total_quantity{};
    std::uint32_t order_count{};
  };

  struct OrderNode {
    OrderId id{};
    Side side{Side::None};
    Price price{};
    Quantity quantity{};
    std::uint64_t priority{};
    std::uint32_t previous{kNoNode};
    std::uint32_t next{kNoNode};
    bool active{};
  };

  ApplyCode validate_event(const Event& event) const noexcept;
  ApplyCode validate_add(const Event& event) const noexcept;
  std::size_t price_index(Price price) const noexcept;
  Price price_at(std::size_t index) const noexcept;
  PriceLevel& level_for(Side side, std::size_t index) noexcept;
  const PriceLevel& level_for(Side side, std::size_t index) const noexcept;
  std::uint32_t reserve_node() noexcept;
  void release_node(std::uint32_t node_index) noexcept;
  void append(std::uint32_t node_index) noexcept;
  void unlink(std::uint32_t node_index) noexcept;
  void refresh_best(Side side) noexcept;
  bool crosses(Side taker_side, Price taker_price) const noexcept;
  ApplyOutcome match_and_rest(std::uint32_t incoming_index,
                              Sequence sequence,
                              TradeBuffer* trades) noexcept;

  BookConfig config_;
  std::size_t level_count_;
  std::vector<PriceLevel> bid_levels_;
  std::vector<PriceLevel> ask_levels_;
  std::vector<OrderNode> nodes_;
  std::vector<std::uint32_t> free_slots_;
  std::size_t free_count_;
  detail::FixedIdIndex id_index_;
  std::size_t best_bid_index_{kNoLevel};
  std::size_t best_ask_index_{kNoLevel};
  std::size_t live_order_count_{};
  std::uint64_t next_priority_{1};
};

}  // namespace matching_engine
