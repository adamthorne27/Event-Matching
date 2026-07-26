#include "matching_engine/replay.h"

#include <cstddef>
#include <cstdint>
#include <locale>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace matching_engine {
namespace {

void hash_text(Fnv1a64& hash, std::string_view text) noexcept {
  for (const char byte : text) {
    hash.add_u8(static_cast<std::uint8_t>(
        static_cast<unsigned char>(byte)));
  }
  hash.add_u8(0);
}

void hash_event_fields(Fnv1a64& hash, const Event& event) noexcept {
  hash.add_u64(event.sequence);
  hash.add_u64(event.order_id);
  hash.add_u64(event.auxiliary);
  hash.add_u32(static_cast<std::uint32_t>(event.price));
  hash.add_u32(event.quantity);
  hash.add_u8(static_cast<std::uint8_t>(event.type));
  hash.add_u8(static_cast<std::uint8_t>(event.message_class));
  hash.add_u8(static_cast<std::uint8_t>(event.side));
}

void hash_apply_outcome(Fnv1a64& hash,
                        const ApplyOutcome& outcome) noexcept {
  hash.add_u8(static_cast<std::uint8_t>(outcome.code));
  hash.add_u32(outcome.executed_quantity);
  hash.add_u32(outcome.trade_count);
  hash.add_u32(outcome.remaining_quantity);
}

void hash_trade(Fnv1a64& hash, const Trade& trade) noexcept {
  hash.add_u64(trade.sequence);
  hash.add_u64(trade.maker_id);
  hash.add_u64(trade.taker_id);
  hash.add_u32(static_cast<std::uint32_t>(trade.price));
  hash.add_u32(trade.quantity);
}

std::string_view event_type_name(EventType type) noexcept {
  switch (type) {
    case EventType::Quote:
      return "Quote";
    case EventType::Add:
      return "Add";
    case EventType::Cancel:
      return "Cancel";
    case EventType::Modify:
      return "Modify";
    case EventType::Execute:
      return "Execute";
    case EventType::Gap:
      return "Gap";
    case EventType::Malformed:
      return "Malformed";
  }
  return "Unknown";
}

std::string_view message_class_name(MessageClass message_class) noexcept {
  switch (message_class) {
    case MessageClass::Quote:
      return "Quote";
    case MessageClass::Order:
      return "Order";
    case MessageClass::Trade:
      return "Trade";
    case MessageClass::Control:
      return "Control";
  }
  return "Unknown";
}

std::string_view side_name(Side side) noexcept {
  switch (side) {
    case Side::Buy:
      return "Buy";
    case Side::Sell:
      return "Sell";
    case Side::None:
      return "None";
  }
  return "Unknown";
}

std::string_view apply_code_name(ApplyCode code) noexcept {
  switch (code) {
    case ApplyCode::Applied:
      return "Applied";
    case ApplyCode::Malformed:
      return "Malformed";
    case ApplyCode::SequenceMismatch:
      return "SequenceMismatch";
    case ApplyCode::DuplicateOrderId:
      return "DuplicateOrderId";
    case ApplyCode::MissingOrderId:
      return "MissingOrderId";
    case ApplyCode::InvalidSide:
      return "InvalidSide";
    case ApplyCode::InvalidPrice:
      return "InvalidPrice";
    case ApplyCode::InvalidQuantity:
      return "InvalidQuantity";
    case ApplyCode::InsufficientCapacity:
      return "InsufficientCapacity";
    case ApplyCode::InvalidGap:
      return "InvalidGap";
  }
  return "Unknown";
}

}  // namespace

ReplayEngine::ReplayEngine(ReplayConfig config)
    : config_(config),
      book_(config.book),
      trade_storage_(config.book.max_orders),
      internal_trades_{trade_storage_.data(), trade_storage_.size()},
      expected_(config.initial_sequence) {
  hash_text(replay_hash_, "matching_engine_replay_v1");
  replay_hash_.add_u32(static_cast<std::uint32_t>(config_.book.min_price));
  replay_hash_.add_u32(static_cast<std::uint32_t>(config_.book.max_price));
  replay_hash_.add_u32(config_.book.max_orders);
  replay_hash_.add_u64(config_.initial_sequence);
  replay_hash_.add_u64(config_.seed);
}

ProcessOutcome ReplayEngine::process(const Event& event,
                                     TradeBuffer* trades) noexcept {
  ProcessOutcome result{ApplyOutcome{ApplyCode::Applied}, expected_,
                        expected_};
  internal_trades_.reset();
  if (trades != nullptr) {
    trades->reset();
  }

  ++counters_.processed;
  switch (event.message_class) {
    case MessageClass::Quote:
      ++counters_.quotes;
      break;
    case MessageClass::Order:
      ++counters_.orders;
      break;
    case MessageClass::Trade:
      ++counters_.trades;
      break;
    case MessageClass::Control:
      ++counters_.controls;
      break;
  }

  if (event.type == EventType::Malformed) {
    ++counters_.malformed;
    result.apply.code = ApplyCode::Malformed;
  } else if (event.type == EventType::Gap) {
    ++counters_.gaps;
    if (event.sequence != expected_) {
      result.apply.code = ApplyCode::SequenceMismatch;
    } else if (event.auxiliary < expected_) {
      result.apply.code = ApplyCode::InvalidGap;
    } else {
      expected_ = event.auxiliary + 1U;
    }
  } else if (event.sequence != expected_) {
    result.apply.code = ApplyCode::SequenceMismatch;
  } else {
    if (event.type == EventType::Quote) {
      if (event.side != Side::Buy && event.side != Side::Sell) {
        result.apply.code = ApplyCode::InvalidSide;
      } else if (event.price < config_.book.min_price ||
                 event.price > config_.book.max_price) {
        result.apply.code = ApplyCode::InvalidPrice;
      } else if (event.quantity == 0) {
        result.apply.code = ApplyCode::InvalidQuantity;
      } else {
        QuoteState& quote =
            event.side == Side::Buy ? bid_quote_ : ask_quote_;
        quote = QuoteState{true, event.price, event.quantity};
      }
    } else {
      result.apply = book_.apply(event, &internal_trades_);
    }
    expected_ += 1U;
  }

  result.expected_after = expected_;
  if (result.apply.code == ApplyCode::Applied) {
    ++counters_.accepted;
  } else {
    ++counters_.rejected;
  }
  counters_.executions += result.apply.trade_count;

  if (trades != nullptr) {
    for (std::size_t index = 0; index < internal_trades_.size(); ++index) {
      trades->push(internal_trades_[index]);
    }
  }

  hash_event_fields(replay_hash_, event);
  hash_apply_outcome(replay_hash_, result.apply);
  replay_hash_.add_u64(result.expected_before);
  replay_hash_.add_u64(result.expected_after);
  replay_hash_.add_u64(
      static_cast<std::uint64_t>(internal_trades_.size()));
  replay_hash_.add_u8(internal_trades_.overflow ? 1U : 0U);
  for (std::size_t index = 0; index < internal_trades_.size(); ++index) {
    hash_trade(replay_hash_, internal_trades_[index]);
  }
  return result;
}

const OrderBook& ReplayEngine::book() const noexcept { return book_; }

const ReplayCounters& ReplayEngine::counters() const noexcept {
  return counters_;
}

std::uint64_t ReplayEngine::final_digest() const noexcept {
  Fnv1a64 hash = replay_hash_;
  hash.add_u64(expected_);
  hash.add_u64(counters_.processed);
  hash.add_u64(counters_.accepted);
  hash.add_u64(counters_.rejected);
  hash.add_u64(counters_.quotes);
  hash.add_u64(counters_.orders);
  hash.add_u64(counters_.trades);
  hash.add_u64(counters_.controls);
  hash.add_u64(counters_.gaps);
  hash.add_u64(counters_.malformed);
  hash.add_u64(counters_.executions);
  hash.add_u8(bid_quote_.present ? 1U : 0U);
  hash.add_u32(static_cast<std::uint32_t>(bid_quote_.price));
  hash.add_u32(bid_quote_.quantity);
  hash.add_u8(ask_quote_.present ? 1U : 0U);
  hash.add_u32(static_cast<std::uint32_t>(ask_quote_.price));
  hash.add_u32(ask_quote_.quantity);
  hash.add_u64(book_.canonical_digest());
  return hash.value();
}

ReplayRun replay_events(std::span<const Event> events, ReplayConfig config) {
  ReplayEngine engine{config};
  std::vector<Trade> trade_storage(config.book.max_orders);
  TradeBuffer trades{trade_storage.data(), trade_storage.size()};
  std::ostringstream output;
  output.imbue(std::locale::classic());
  output << "matching_engine_replay_v1\n";
  output << "config min_price=" << config.book.min_price
         << " max_price=" << config.book.max_price
         << " max_orders=" << config.book.max_orders
         << " initial_sequence=" << config.initial_sequence
         << " seed=" << config.seed << '\n';

  for (std::size_t event_index = 0; event_index < events.size();
       ++event_index) {
    const Event& event = events[event_index];
    const ProcessOutcome outcome = engine.process(event, &trades);
    output << "event index=" << event_index
           << " type=" << event_type_name(event.type)
           << " class=" << message_class_name(event.message_class)
           << " sequence=" << event.sequence
           << " order_id=" << event.order_id
           << " auxiliary=" << event.auxiliary
           << " side=" << side_name(event.side)
           << " price=" << event.price
           << " quantity=" << event.quantity
           << " code=" << apply_code_name(outcome.apply.code)
           << " executed_quantity=" << outcome.apply.executed_quantity
           << " trade_count=" << outcome.apply.trade_count
           << " remaining_quantity=" << outcome.apply.remaining_quantity
           << " expected_before=" << outcome.expected_before
           << " expected_after=" << outcome.expected_after
           << " captured_trades=" << trades.size()
           << " trade_overflow=" << (trades.overflow ? 1 : 0) << '\n';

    for (std::size_t trade_index = 0; trade_index < trades.size();
         ++trade_index) {
      const Trade& trade = trades[trade_index];
      output << "trade event_index=" << event_index
             << " trade_index=" << trade_index
             << " sequence=" << trade.sequence
             << " maker_id=" << trade.maker_id
             << " taker_id=" << trade.taker_id
             << " price=" << trade.price
             << " quantity=" << trade.quantity << '\n';
    }
  }

  const ReplayCounters counters = engine.counters();
  const std::uint64_t digest = engine.final_digest();
  const std::uint64_t book_digest = engine.book().canonical_digest();
  const InvariantResult invariant = engine.book().check_invariants();
  output << "counters processed=" << counters.processed
         << " accepted=" << counters.accepted
         << " rejected=" << counters.rejected
         << " quotes=" << counters.quotes
         << " orders=" << counters.orders
         << " trades=" << counters.trades
         << " controls=" << counters.controls
         << " gaps=" << counters.gaps
         << " malformed=" << counters.malformed
         << " executions=" << counters.executions << '\n';
  output << "book_digest=" << book_digest << '\n';
  output << "final_digest=" << digest << '\n';
  output << "invariant ok=" << (invariant.ok ? 1 : 0);
  if (!invariant.ok) {
    output << " name=" << invariant.invariant
           << " expected=" << invariant.expected
           << " observed=" << invariant.observed;
  }
  output << '\n';

  return ReplayRun{counters, digest, output.str()};
}

}  // namespace matching_engine
