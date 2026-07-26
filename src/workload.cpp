#include "matching_engine/workload.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace matching_engine {
namespace {

constexpr std::uint64_t kPercentScale = 100;
constexpr Quantity kMaximumGeneratedQuantity = 100;

std::uint64_t draw_bounded(std::mt19937_64& random,
                           std::uint64_t upper_bound) {
  const std::uint64_t rejection_limit = (0U - upper_bound) % upper_bound;
  std::uint64_t value = random();
  while (value < rejection_limit) {
    value = random();
  }
  return value % upper_bound;
}

Price draw_price(std::mt19937_64& random, std::int64_t minimum,
                 std::int64_t maximum) {
  const std::uint64_t width =
      static_cast<std::uint64_t>(maximum - minimum) + 1U;
  const std::int64_t offset =
      static_cast<std::int64_t>(draw_bounded(random, width));
  return static_cast<Price>(minimum + offset);
}

Quantity draw_quantity(std::mt19937_64& random) {
  return static_cast<Quantity>(
      draw_bounded(random, kMaximumGeneratedQuantity) + 1U);
}

Side draw_side(std::mt19937_64& random) {
  return draw_bounded(random, 2) == 0 ? Side::Buy : Side::Sell;
}

Side other_side(Side side) {
  return side == Side::Buy ? Side::Sell : Side::Buy;
}

struct LiveOrder {
  Side side;
  Price price;
  Quantity quantity;
  std::size_t live_index;
};

struct MatchResult {
  std::uint32_t trades{};
};

class GeneratorBook {
 public:
  bool empty() const noexcept { return live_ids_.empty(); }
  std::size_t size() const noexcept { return live_ids_.size(); }

  OrderId select_order(std::mt19937_64& random) const {
    const std::size_t index = static_cast<std::size_t>(
        draw_bounded(random, static_cast<std::uint64_t>(live_ids_.size())));
    return live_ids_[index];
  }

  LiveOrder order(OrderId order_id) const { return orders_.at(order_id); }

  std::optional<Price> best_bid() const noexcept {
    if (bids_.empty()) {
      return std::nullopt;
    }
    return bids_.rbegin()->first;
  }

  std::optional<Price> best_ask() const noexcept {
    if (asks_.empty()) {
      return std::nullopt;
    }
    return asks_.begin()->first;
  }

  std::optional<Price> best_opposite(Side incoming_side) const noexcept {
    return incoming_side == Side::Buy ? best_ask() : best_bid();
  }

  MatchResult add(OrderId order_id, Side side, Price price,
                  Quantity quantity) {
    Quantity remaining = quantity;
    std::uint32_t trades = 0;
    std::map<Price, std::deque<OrderId>>& opposite_levels =
        side == Side::Buy ? asks_ : bids_;

    while (remaining != 0 && !opposite_levels.empty()) {
      auto level = side == Side::Buy ? opposite_levels.begin()
                                     : std::prev(opposite_levels.end());
      const bool crosses = side == Side::Buy ? price >= level->first
                                             : price <= level->first;
      if (!crosses) {
        break;
      }

      const OrderId maker_id = level->second.front();
      auto maker = orders_.find(maker_id);
      const Quantity executed = std::min(remaining, maker->second.quantity);
      remaining -= executed;
      maker->second.quantity -= executed;
      ++trades;

      if (maker->second.quantity == 0) {
        level->second.pop_front();
        if (level->second.empty()) {
          opposite_levels.erase(level);
        }
        erase_live_order(maker_id);
      }
    }

    if (remaining != 0) {
      rest(order_id, side, price, remaining);
    }
    return MatchResult{trades};
  }

  void cancel(OrderId order_id) {
    erase_from_level(order_id);
    erase_live_order(order_id);
  }

  MatchResult modify(OrderId order_id, Price price, Quantity quantity) {
    const LiveOrder existing = order(order_id);
    if (price == existing.price && quantity <= existing.quantity) {
      orders_.at(order_id).quantity = quantity;
      return MatchResult{0};
    }

    cancel(order_id);
    return add(order_id, existing.side, price, quantity);
  }

 private:
  using Levels = std::map<Price, std::deque<OrderId>>;

  Levels& levels(Side side) noexcept {
    return side == Side::Buy ? bids_ : asks_;
  }

  void rest(OrderId order_id, Side side, Price price, Quantity quantity) {
    const std::size_t live_index = live_ids_.size();
    live_ids_.push_back(order_id);
    orders_.emplace(order_id,
                    LiveOrder{side, price, quantity, live_index});
    levels(side)[price].push_back(order_id);
  }

  void erase_from_level(OrderId order_id) {
    const LiveOrder existing = order(order_id);
    Levels& side_levels = levels(existing.side);
    auto level = side_levels.find(existing.price);
    assert(level != side_levels.end());
    auto position =
        std::find(level->second.begin(), level->second.end(), order_id);
    assert(position != level->second.end());
    level->second.erase(position);
    if (level->second.empty()) {
      side_levels.erase(level);
    }
  }

  void erase_live_order(OrderId order_id) {
    auto existing = orders_.find(order_id);
    assert(existing != orders_.end());
    const std::size_t removed_index = existing->second.live_index;
    const std::size_t last_index = live_ids_.size() - 1U;
    if (removed_index != last_index) {
      const OrderId moved_id = live_ids_[last_index];
      live_ids_[removed_index] = moved_id;
      orders_.at(moved_id).live_index = removed_index;
    }
    live_ids_.pop_back();
    orders_.erase(existing);
  }

  Levels bids_;
  Levels asks_;
  std::map<OrderId, LiveOrder> orders_;
  std::vector<OrderId> live_ids_;
};

enum class Action : std::uint8_t {
  Quote,
  Add,
  Cancel,
  Modify,
  Execute,
};

Action draw_action(std::mt19937_64& random,
                   const WorkloadConfig& config) {
  const std::uint32_t roll =
      static_cast<std::uint32_t>(draw_bounded(random, kPercentScale));
  std::uint32_t threshold = config.quote_percent;
  if (roll < threshold) {
    return Action::Quote;
  }
  threshold += config.add_percent;
  if (roll < threshold) {
    return Action::Add;
  }
  threshold += config.cancel_percent;
  if (roll < threshold) {
    return Action::Cancel;
  }
  threshold += config.modify_percent;
  if (roll < threshold) {
    return Action::Modify;
  }
  return Action::Execute;
}

std::optional<Price> passive_price(std::mt19937_64& random,
                                   const GeneratorBook& book, Side side,
                                   const BookConfig& config) {
  std::int64_t minimum = config.min_price;
  std::int64_t maximum = config.max_price;
  if (side == Side::Buy) {
    const std::optional<Price> best_ask = book.best_ask();
    if (best_ask.has_value()) {
      maximum = static_cast<std::int64_t>(*best_ask) - 1;
    }
  } else {
    const std::optional<Price> best_bid = book.best_bid();
    if (best_bid.has_value()) {
      minimum = static_cast<std::int64_t>(*best_bid) + 1;
    }
  }
  if (minimum > maximum) {
    return std::nullopt;
  }
  return draw_price(random, minimum, maximum);
}

std::pair<Side, Price> draw_passive_add(std::mt19937_64& random,
                                        const GeneratorBook& book,
                                        const BookConfig& config) {
  Side side = draw_side(random);
  std::optional<Price> price = passive_price(random, book, side, config);
  if (!price.has_value()) {
    side = other_side(side);
    price = passive_price(random, book, side, config);
  }
  assert(price.has_value());
  return {side, *price};
}

std::pair<Side, Price> draw_add(std::mt19937_64& random,
                                const GeneratorBook& book,
                                const WorkloadConfig& config) {
  const bool aggressive =
      draw_bounded(random, kPercentScale) < config.aggressive_add_percent;
  if (!aggressive || book.empty()) {
    return draw_passive_add(random, book, config.book);
  }

  Side side = draw_side(random);
  std::optional<Price> opposite = book.best_opposite(side);
  if (!opposite.has_value()) {
    side = other_side(side);
    opposite = book.best_opposite(side);
  }
  assert(opposite.has_value());
  return {side, *opposite};
}

void record_expected(ReplayCounters& counters, const Event& event,
                     std::uint32_t match_trades) {
  ++counters.processed;
  ++counters.accepted;
  switch (event.message_class) {
    case MessageClass::Quote:
      ++counters.quotes;
      break;
    case MessageClass::Order:
      ++counters.orders;
      break;
    case MessageClass::Trade:
      ++counters.trades;
      break;
    case MessageClass::Control:
      ++counters.controls;
      break;
  }
  counters.executions += match_trades;
}

void validate_config(const WorkloadConfig& config) {
  const std::uint64_t action_total =
      static_cast<std::uint64_t>(config.quote_percent) +
      config.add_percent + config.cancel_percent + config.modify_percent +
      config.execute_percent;
  if (action_total != kPercentScale || config.messages == 0 ||
      config.book.max_orders == 0 ||
      config.book.min_price > config.book.max_price ||
      config.aggressive_add_percent > kPercentScale) {
    throw std::invalid_argument("invalid workload configuration");
  }
}

}  // namespace

GeneratedWorkload generate_workload(const WorkloadConfig& config) {
  validate_config(config);

  std::mt19937_64 random{config.seed};
  GeneratorBook book;
  GeneratedWorkload workload;
  workload.events.reserve(config.messages);
  OrderId next_order_id = 1;

  for (std::size_t index = 0; index < config.messages; ++index) {
    const Sequence sequence = static_cast<Sequence>(index) + 1U;
    Action action = draw_action(random, config);
    if (book.empty() &&
        (action == Action::Cancel || action == Action::Modify ||
         action == Action::Execute)) {
      action = Action::Add;
    }
    if (action == Action::Add &&
        book.size() >= static_cast<std::size_t>(config.book.max_orders)) {
      action = Action::Execute;
    }

    Event event;
    std::uint32_t match_trades = 0;
    switch (action) {
      case Action::Quote: {
        const Side side = draw_side(random);
        const Price price =
            draw_price(random, config.book.min_price, config.book.max_price);
        event = Event::quote(sequence, side, price, draw_quantity(random));
        break;
      }
      case Action::Add: {
        const auto [side, price] = draw_add(random, book, config);
        const Quantity quantity = draw_quantity(random);
        const OrderId order_id = next_order_id;
        ++next_order_id;
        event = Event::add(sequence, order_id, side, price, quantity);
        match_trades = book.add(order_id, side, price, quantity).trades;
        break;
      }
      case Action::Cancel: {
        const OrderId order_id = book.select_order(random);
        event = Event::cancel(sequence, order_id);
        book.cancel(order_id);
        break;
      }
      case Action::Modify: {
        const OrderId order_id = book.select_order(random);
        const Price price =
            draw_price(random, config.book.min_price, config.book.max_price);
        const Quantity quantity = draw_quantity(random);
        event = Event::modify(sequence, order_id, price, quantity);
        match_trades = book.modify(order_id, price, quantity).trades;
        break;
      }
      case Action::Execute: {
        const OrderId order_id = book.select_order(random);
        const Quantity quantity = book.order(order_id).quantity;
        event = Event::execute(sequence, order_id, quantity);
        book.cancel(order_id);
        break;
      }
    }

    workload.events.push_back(event);
    record_expected(workload.expected_classes, event, match_trades);
  }

  return workload;
}

}  // namespace matching_engine
