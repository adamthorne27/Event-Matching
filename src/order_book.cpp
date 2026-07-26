#include "matching_engine/order_book.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "matching_engine/fnv1a.h"

namespace matching_engine {
namespace {

std::size_t checked_level_count(BookConfig config) {
  if (config.min_price > config.max_price) {
    throw std::invalid_argument("minimum price exceeds maximum price");
  }

  const std::uint64_t count =
      static_cast<std::uint64_t>(static_cast<std::int64_t>(config.max_price) -
                                 static_cast<std::int64_t>(config.min_price)) +
      1U;
  if (count > std::numeric_limits<std::size_t>::max()) {
    throw std::length_error("price range exceeds addressable storage");
  }
  return static_cast<std::size_t>(count);
}

}  // namespace

bool TradeBuffer::push(const Trade& trade) noexcept {
  if (data == nullptr || used >= capacity) {
    overflow = true;
    return false;
  }
  data[used] = trade;
  ++used;
  return true;
}

OrderBook::OrderBook(BookConfig config)
    : config_(config),
      level_count_(checked_level_count(config)),
      bid_levels_(level_count_),
      ask_levels_(level_count_),
      nodes_(config.max_orders),
      free_slots_(config.max_orders),
      free_count_(config.max_orders),
      id_index_(config.max_orders) {
  for (std::size_t index = 0; index < free_slots_.size(); ++index) {
    free_slots_[index] = static_cast<std::uint32_t>(
        free_slots_.size() - 1U - index);
  }
}

ApplyCode OrderBook::validate_add(const Event& event) const noexcept {
  if (id_index_.find(event.order_id).has_value()) {
    return ApplyCode::DuplicateOrderId;
  }
  if (event.side != Side::Buy && event.side != Side::Sell) {
    return ApplyCode::InvalidSide;
  }
  if (event.price < config_.min_price || event.price > config_.max_price) {
    return ApplyCode::InvalidPrice;
  }
  if (event.quantity == 0) {
    return ApplyCode::InvalidQuantity;
  }
  if (free_count_ == 0) {
    return ApplyCode::InsufficientCapacity;
  }
  return ApplyCode::Applied;
}

ApplyCode OrderBook::validate_event(const Event& event) const noexcept {
  if (event.type == EventType::Add) {
    return validate_add(event);
  }
  if (event.type != EventType::Cancel && event.type != EventType::Modify &&
      event.type != EventType::Execute) {
    return ApplyCode::Malformed;
  }

  const std::optional<std::uint32_t> node_index =
      id_index_.find(event.order_id);
  if (!node_index.has_value()) {
    return ApplyCode::MissingOrderId;
  }

  if (event.type == EventType::Modify) {
    if (event.price < config_.min_price || event.price > config_.max_price) {
      return ApplyCode::InvalidPrice;
    }
    if (event.quantity == 0) {
      return ApplyCode::InvalidQuantity;
    }
  }

  if (event.type == EventType::Execute &&
      (event.quantity == 0 || event.quantity > nodes_[*node_index].quantity)) {
    return ApplyCode::InvalidQuantity;
  }

  return ApplyCode::Applied;
}

std::size_t OrderBook::price_index(Price price) const noexcept {
  return static_cast<std::size_t>(static_cast<std::int64_t>(price) -
                                  static_cast<std::int64_t>(config_.min_price));
}

Price OrderBook::price_at(std::size_t index) const noexcept {
  return static_cast<Price>(static_cast<std::int64_t>(config_.min_price) +
                            static_cast<std::int64_t>(index));
}

OrderBook::PriceLevel& OrderBook::level_for(Side side,
                                            std::size_t index) noexcept {
  return side == Side::Buy ? bid_levels_[index] : ask_levels_[index];
}

const OrderBook::PriceLevel& OrderBook::level_for(
    Side side, std::size_t index) const noexcept {
  return side == Side::Buy ? bid_levels_[index] : ask_levels_[index];
}

std::uint32_t OrderBook::reserve_node() noexcept {
  --free_count_;
  return free_slots_[free_count_];
}

void OrderBook::release_node(std::uint32_t node_index) noexcept {
  nodes_[node_index] = OrderNode{};
  free_slots_[free_count_] = node_index;
  ++free_count_;
  --live_order_count_;
}

void OrderBook::append(std::uint32_t node_index) noexcept {
  OrderNode& node = nodes_[node_index];
  const std::size_t index = price_index(node.price);
  PriceLevel& level = level_for(node.side, index);

  node.previous = level.tail;
  node.next = kNoNode;
  if (level.tail == kNoNode) {
    level.head = node_index;
  } else {
    nodes_[level.tail].next = node_index;
  }
  level.tail = node_index;
  level.total_quantity += node.quantity;
  ++level.order_count;

  if (node.side == Side::Buy &&
      (best_bid_index_ == kNoLevel || index > best_bid_index_)) {
    best_bid_index_ = index;
  }
  if (node.side == Side::Sell &&
      (best_ask_index_ == kNoLevel || index < best_ask_index_)) {
    best_ask_index_ = index;
  }
}

void OrderBook::unlink(std::uint32_t node_index) noexcept {
  OrderNode& node = nodes_[node_index];
  const std::size_t index = price_index(node.price);
  PriceLevel& level = level_for(node.side, index);

  if (node.previous == kNoNode) {
    level.head = node.next;
  } else {
    nodes_[node.previous].next = node.next;
  }
  if (node.next == kNoNode) {
    level.tail = node.previous;
  } else {
    nodes_[node.next].previous = node.previous;
  }

  level.total_quantity -= node.quantity;
  --level.order_count;
  node.previous = kNoNode;
  node.next = kNoNode;

  const bool removed_best =
      (node.side == Side::Buy && best_bid_index_ == index) ||
      (node.side == Side::Sell && best_ask_index_ == index);
  if (level.order_count == 0 && removed_best) {
    refresh_best(node.side);
  }
}

void OrderBook::refresh_best(Side side) noexcept {
  if (side == Side::Buy) {
    std::size_t index = best_bid_index_;
    while (index != 0) {
      --index;
      if (bid_levels_[index].order_count != 0) {
        best_bid_index_ = index;
        return;
      }
    }
    best_bid_index_ = kNoLevel;
    return;
  }

  std::size_t index = best_ask_index_ + 1U;
  while (index < level_count_) {
    if (ask_levels_[index].order_count != 0) {
      best_ask_index_ = index;
      return;
    }
    ++index;
  }
  best_ask_index_ = kNoLevel;
}

bool OrderBook::crosses(Side taker_side, Price taker_price) const noexcept {
  if (taker_side == Side::Buy) {
    return best_ask_index_ != kNoLevel &&
           taker_price >= price_at(best_ask_index_);
  }
  return best_bid_index_ != kNoLevel &&
         taker_price <= price_at(best_bid_index_);
}

ApplyOutcome OrderBook::match_and_rest(std::uint32_t incoming_index,
                                       Sequence sequence,
                                       TradeBuffer* trades) noexcept {
  OrderNode& incoming = nodes_[incoming_index];
  const OrderId incoming_id = incoming.id;
  const Side incoming_side = incoming.side;
  const Price incoming_price = incoming.price;
  Quantity remaining = incoming.quantity;
  ApplyOutcome outcome{ApplyCode::Applied, 0, 0, incoming.quantity};

  while (remaining != 0 && crosses(incoming_side, incoming_price)) {
    const std::size_t maker_level_index =
        incoming_side == Side::Buy ? best_ask_index_ : best_bid_index_;
    PriceLevel& maker_level = incoming_side == Side::Buy
                                  ? ask_levels_[maker_level_index]
                                  : bid_levels_[maker_level_index];
    const std::uint32_t maker_index = maker_level.head;
    OrderNode& maker = nodes_[maker_index];
    const Quantity executed = std::min(remaining, maker.quantity);

    if (trades != nullptr) {
      trades->push(
          Trade{sequence, maker.id, incoming_id, maker.price, executed});
    }
    ++outcome.trade_count;
    outcome.executed_quantity += executed;
    remaining -= executed;
    maker.quantity -= executed;
    maker_level.total_quantity -= executed;

    if (maker.quantity == 0) {
      unlink(maker_index);
      id_index_.erase(maker.id);
      release_node(maker_index);
    }
  }

  if (remaining == 0) {
    id_index_.erase(incoming_id);
    release_node(incoming_index);
  } else {
    incoming.quantity = remaining;
    incoming.priority = next_priority_;
    ++next_priority_;
    append(incoming_index);
  }

  outcome.remaining_quantity = remaining;
  return outcome;
}

ApplyOutcome OrderBook::apply(const Event& event,
                              TradeBuffer* trades) noexcept {
  const ApplyCode validation = validate_event(event);
  if (validation != ApplyCode::Applied) {
    return ApplyOutcome{validation};
  }

  if (event.type == EventType::Cancel) {
    const std::uint32_t node_index = *id_index_.find(event.order_id);
    const OrderId order_id = nodes_[node_index].id;
    unlink(node_index);
    id_index_.erase(order_id);
    release_node(node_index);
    return ApplyOutcome{ApplyCode::Applied, 0, 0, 0};
  }

  if (event.type == EventType::Execute) {
    const std::uint32_t node_index = *id_index_.find(event.order_id);
    OrderNode& node = nodes_[node_index];
    const Quantity remaining = node.quantity - event.quantity;
    if (remaining == 0) {
      const OrderId order_id = node.id;
      unlink(node_index);
      id_index_.erase(order_id);
      release_node(node_index);
    } else {
      PriceLevel& level = level_for(node.side, price_index(node.price));
      node.quantity = remaining;
      level.total_quantity -= event.quantity;
    }
    return ApplyOutcome{ApplyCode::Applied, event.quantity, 0, remaining};
  }

  if (event.type == EventType::Modify) {
    const std::uint32_t node_index = *id_index_.find(event.order_id);
    OrderNode& node = nodes_[node_index];
    if (event.price == node.price && event.quantity <= node.quantity) {
      PriceLevel& level = level_for(node.side, price_index(node.price));
      level.total_quantity -= node.quantity - event.quantity;
      node.quantity = event.quantity;
      return ApplyOutcome{ApplyCode::Applied, 0, 0, event.quantity};
    }

    unlink(node_index);
    node.price = event.price;
    node.quantity = event.quantity;
    node.priority = 0;
    return match_and_rest(node_index, event.sequence, trades);
  }

  const std::uint32_t incoming_index = reserve_node();
  if (!id_index_.insert(event.order_id, incoming_index)) {
    free_slots_[free_count_] = incoming_index;
    ++free_count_;
    return ApplyOutcome{ApplyCode::InsufficientCapacity};
  }

  nodes_[incoming_index] = OrderNode{event.order_id, event.side, event.price,
                                     event.quantity, 0, kNoNode, kNoNode, true};
  ++live_order_count_;
  return match_and_rest(incoming_index, event.sequence, trades);
}

std::optional<OrderView> OrderBook::find_order(OrderId id) const noexcept {
  const std::optional<std::uint32_t> index = id_index_.find(id);
  if (!index.has_value()) {
    return std::nullopt;
  }

  const OrderNode& node = nodes_[*index];
  if (!node.active) {
    return std::nullopt;
  }
  return OrderView{node.id, node.side, node.price, node.quantity,
                   node.priority};
}

std::optional<Price> OrderBook::best_bid() const noexcept {
  if (best_bid_index_ == kNoLevel) {
    return std::nullopt;
  }
  return price_at(best_bid_index_);
}

std::optional<Price> OrderBook::best_ask() const noexcept {
  if (best_ask_index_ == kNoLevel) {
    return std::nullopt;
  }
  return price_at(best_ask_index_);
}

std::size_t OrderBook::live_orders() const noexcept {
  return live_order_count_;
}

std::uint64_t OrderBook::canonical_digest() const noexcept {
  Fnv1a64 hash;
  hash.add_u64(static_cast<std::uint64_t>(live_order_count_));

  for (std::size_t level_index = level_count_; level_index != 0;
       --level_index) {
    std::uint32_t node_index = bid_levels_[level_index - 1U].head;
    while (node_index != kNoNode) {
      const OrderNode& node = nodes_[node_index];
      hash.add_u8(static_cast<std::uint8_t>(node.side));
      hash.add_u64(node.id);
      hash.add_u32(static_cast<std::uint32_t>(node.price));
      hash.add_u32(node.quantity);
      hash.add_u64(node.priority);
      node_index = node.next;
    }
  }

  for (std::size_t level_index = 0; level_index < level_count_;
       ++level_index) {
    std::uint32_t node_index = ask_levels_[level_index].head;
    while (node_index != kNoNode) {
      const OrderNode& node = nodes_[node_index];
      hash.add_u8(static_cast<std::uint8_t>(node.side));
      hash.add_u64(node.id);
      hash.add_u32(static_cast<std::uint32_t>(node.price));
      hash.add_u32(node.quantity);
      hash.add_u64(node.priority);
      node_index = node.next;
    }
  }

  return hash.value();
}

InvariantResult OrderBook::check_invariants() const {
  const auto failure = [](std::string invariant, std::string expected,
                          std::string observed) {
    return InvariantResult{false, invariant, expected, observed};
  };
  const auto node_text = [](std::uint32_t node_index) {
    return node_index == kNoNode ? std::string{"none"}
                                 : std::to_string(node_index);
  };
  const auto level_text = [](std::size_t level_index) {
    return level_index == kNoLevel ? std::string{"none"}
                                   : std::to_string(level_index);
  };

  if (nodes_.size() != static_cast<std::size_t>(config_.max_orders)) {
    return failure("node_pool_capacity", std::to_string(config_.max_orders),
                   std::to_string(nodes_.size()));
  }
  if (free_slots_.size() != nodes_.size()) {
    return failure("free_stack_capacity", std::to_string(nodes_.size()),
                   std::to_string(free_slots_.size()));
  }
  if (bid_levels_.size() != level_count_ ||
      ask_levels_.size() != level_count_) {
    return failure("price_level_capacity", std::to_string(level_count_),
                   "bids=" + std::to_string(bid_levels_.size()) +
                       ",asks=" + std::to_string(ask_levels_.size()));
  }
  if (free_count_ > free_slots_.size()) {
    return failure("free_slot_count", "at most " +
                                                std::to_string(free_slots_.size()),
                   std::to_string(free_count_));
  }
  if (live_order_count_ > nodes_.size()) {
    return failure("live_order_count", "at most " +
                                                 std::to_string(nodes_.size()),
                   std::to_string(live_order_count_));
  }

  std::vector<std::uint8_t> free_nodes(nodes_.size(), 0);
  std::vector<std::uint8_t> reachable_nodes(nodes_.size(), 0);
  for (std::size_t free_index = 0; free_index < free_count_; ++free_index) {
    const std::uint32_t node_index = free_slots_[free_index];
    if (node_index >= nodes_.size()) {
      return failure("free_slot_range", "node index below " +
                                             std::to_string(nodes_.size()),
                     std::to_string(node_index));
    }
    if (free_nodes[node_index] != 0) {
      return failure("free_slot_uniqueness", "one free-stack entry",
                     "node " + std::to_string(node_index) +
                         " appears more than once");
    }
    if (nodes_[node_index].active) {
      return failure("free_active_partition", "free node is inactive",
                     "node " + std::to_string(node_index) + " is active");
    }
    free_nodes[node_index] = 1;
  }

  std::size_t active_count = 0;
  std::vector<OrderId> active_ids;
  active_ids.reserve(live_order_count_);
  for (std::size_t node_index = 0; node_index < nodes_.size(); ++node_index) {
    const OrderNode& node = nodes_[node_index];
    const bool on_free_stack = free_nodes[node_index] != 0;
    if (node.active == on_free_stack) {
      return failure(
          "free_active_partition", "exactly one of active or free",
          "node " + std::to_string(node_index) +
              (node.active ? " is both active and free"
                           : " is neither active nor free"));
    }
    if (!node.active) {
      continue;
    }

    ++active_count;
    active_ids.push_back(node.id);
    if (node.side != Side::Buy && node.side != Side::Sell) {
      return failure("active_node_side", "Buy or Sell",
                     "node " + std::to_string(node_index) + " has side=" +
                         std::to_string(static_cast<std::uint8_t>(node.side)));
    }
    if (node.price < config_.min_price || node.price > config_.max_price) {
      return failure("active_node_price",
                     std::to_string(config_.min_price) + ".." +
                         std::to_string(config_.max_price),
                     "node " + std::to_string(node_index) + " has price=" +
                         std::to_string(node.price));
    }
    if (node.quantity == 0) {
      return failure("active_node_quantity", "positive quantity",
                     "node " + std::to_string(node_index) + " has quantity=0");
    }
    if (node.priority == 0 || node.priority >= next_priority_) {
      return failure("active_node_priority",
                     "priority in [1," + std::to_string(next_priority_) + ")",
                     "node " + std::to_string(node_index) + " has priority=" +
                         std::to_string(node.priority));
    }

    const std::optional<std::uint32_t> indexed_node =
        id_index_.find(node.id);
    if (!indexed_node.has_value()) {
      return failure("id_index_correspondence",
                     "active order " + std::to_string(node.id) +
                         " indexed at node " + std::to_string(node_index),
                     "order ID is missing from index");
    }
    if (*indexed_node != node_index) {
      return failure("id_index_correspondence",
                     "order " + std::to_string(node.id) + " maps to node " +
                         std::to_string(node_index),
                     "maps to node " + std::to_string(*indexed_node));
    }
  }

  std::sort(active_ids.begin(), active_ids.end());
  for (std::size_t index = 1; index < active_ids.size(); ++index) {
    if (active_ids[index - 1U] == active_ids[index]) {
      return failure("active_order_id_uniqueness", "unique live order IDs",
                     "duplicate order ID " +
                         std::to_string(active_ids[index]));
    }
  }

  if (active_count != live_order_count_) {
    return failure("live_order_count", std::to_string(active_count),
                   std::to_string(live_order_count_));
  }
  if (active_count + free_count_ != nodes_.size()) {
    return failure("node_count_reconciliation", std::to_string(nodes_.size()),
                   "active=" + std::to_string(active_count) +
                       ",free=" + std::to_string(free_count_));
  }
  if (id_index_.size() != active_count) {
    return failure("indexed_order_count", std::to_string(active_count),
                   std::to_string(id_index_.size()));
  }

  for (std::size_t side_index = 0; side_index < 2; ++side_index) {
    const Side side = side_index == 0 ? Side::Buy : Side::Sell;
    const std::vector<PriceLevel>& levels =
        side == Side::Buy ? bid_levels_ : ask_levels_;
    const std::string side_name = side == Side::Buy ? "bid" : "ask";

    for (std::size_t level_index = 0; level_index < level_count_;
         ++level_index) {
      const PriceLevel& level = levels[level_index];
      const std::string level_name =
          side_name + "_level[" + std::to_string(level_index) + "]";

      if (level.order_count == 0) {
        if (level.head != kNoNode || level.tail != kNoNode) {
          return failure(level_name + ".endpoints", "head=none,tail=none",
                         "head=" + node_text(level.head) +
                             ",tail=" + node_text(level.tail));
        }
        if (level.total_quantity != 0) {
          return failure(level_name + ".total_quantity", "0",
                         std::to_string(level.total_quantity));
        }
        continue;
      }

      if (level.head == kNoNode || level.tail == kNoNode) {
        return failure(level_name + ".endpoints",
                       "nonempty head and tail",
                       "head=" + node_text(level.head) +
                           ",tail=" + node_text(level.tail));
      }

      std::uint32_t node_index = level.head;
      std::uint32_t previous = kNoNode;
      std::uint64_t total_quantity = 0;
      std::size_t order_count = 0;
      std::uint64_t previous_priority = 0;
      while (node_index != kNoNode) {
        if (node_index >= nodes_.size()) {
          return failure(level_name + ".node_range",
                         "node index below " + std::to_string(nodes_.size()),
                         std::to_string(node_index));
        }
        if (reachable_nodes[node_index] != 0) {
          return failure("linked_list_ownership",
                         "each active node reachable exactly once",
                         "node " + std::to_string(node_index) +
                             " reached more than once");
        }
        reachable_nodes[node_index] = 1;

        const OrderNode& node = nodes_[node_index];
        if (!node.active) {
          return failure(level_name + ".active_node", "active node",
                         "node " + std::to_string(node_index) +
                             " is inactive");
        }
        if (node.side != side) {
          return failure(level_name + ".side_ownership",
                         side == Side::Buy ? "Buy" : "Sell",
                         "node " + std::to_string(node_index) + " has side=" +
                             std::to_string(
                                 static_cast<std::uint8_t>(node.side)));
        }
        const Price expected_price = price_at(level_index);
        if (node.price != expected_price) {
          return failure(level_name + ".price_ownership",
                         std::to_string(expected_price),
                         "node " + std::to_string(node_index) + " has price=" +
                             std::to_string(node.price));
        }
        if (node.previous != previous) {
          return failure(level_name + ".previous_link",
                         node_text(previous),
                         "node " + std::to_string(node_index) +
                             " previous=" + node_text(node.previous));
        }
        if (node.next != kNoNode) {
          if (node.next >= nodes_.size()) {
            return failure(level_name + ".next_range",
                           "node index below " +
                               std::to_string(nodes_.size()),
                           node_text(node.next));
          }
          if (nodes_[node.next].previous != node_index) {
            return failure(level_name + ".link_symmetry",
                           "next.previous=" + std::to_string(node_index),
                           "next.previous=" +
                               node_text(nodes_[node.next].previous));
          }
        }
        if (order_count != 0 && node.priority <= previous_priority) {
          return failure(level_name + ".priority_order",
                         "strictly increasing priority after " +
                             std::to_string(previous_priority),
                         std::to_string(node.priority));
        }

        total_quantity += node.quantity;
        ++order_count;
        previous_priority = node.priority;
        previous = node_index;
        node_index = node.next;
      }

      if (previous != level.tail) {
        return failure(level_name + ".tail", node_text(previous),
                       node_text(level.tail));
      }
      if (order_count != level.order_count) {
        return failure(level_name + ".order_count",
                       std::to_string(order_count),
                       std::to_string(level.order_count));
      }
      if (total_quantity != level.total_quantity) {
        return failure(level_name + ".total_quantity",
                       std::to_string(total_quantity),
                       std::to_string(level.total_quantity));
      }
    }
  }

  for (std::size_t node_index = 0; node_index < nodes_.size(); ++node_index) {
    const std::uint8_t expected_reachability = nodes_[node_index].active ? 1 : 0;
    if (reachable_nodes[node_index] != expected_reachability) {
      return failure("linked_list_ownership",
                     nodes_[node_index].active ? "reachable once"
                                               : "not reachable",
                     "node " + std::to_string(node_index) + " reached " +
                         std::to_string(reachable_nodes[node_index]) +
                         " times");
    }
  }

  std::size_t expected_best_bid = kNoLevel;
  std::size_t expected_best_ask = kNoLevel;
  for (std::size_t level_index = 0; level_index < level_count_;
       ++level_index) {
    if (bid_levels_[level_index].order_count != 0) {
      expected_best_bid = level_index;
    }
    if (expected_best_ask == kNoLevel &&
        ask_levels_[level_index].order_count != 0) {
      expected_best_ask = level_index;
    }
  }
  if (best_bid_index_ != expected_best_bid) {
    return failure("best_bid_level", level_text(expected_best_bid),
                   level_text(best_bid_index_));
  }
  if (best_ask_index_ != expected_best_ask) {
    return failure("best_ask_level", level_text(expected_best_ask),
                   level_text(best_ask_index_));
  }
  if (expected_best_bid != kNoLevel && expected_best_ask != kNoLevel &&
      price_at(expected_best_bid) >= price_at(expected_best_ask)) {
    return failure("uncrossed_resting_book", "best_bid < best_ask",
                   "best_bid=" + std::to_string(price_at(expected_best_bid)) +
                       ",best_ask=" +
                       std::to_string(price_at(expected_best_ask)));
  }

  return InvariantResult{true, {}, {}, {}};
}

BookStats OrderBook::stats() const noexcept {
  return BookStats{live_order_count_, free_count_, id_index_.size()};
}

}  // namespace matching_engine
