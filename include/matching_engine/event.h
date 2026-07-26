#pragma once

#include <cstdint>

namespace matching_engine {

using Sequence = std::uint64_t;
using OrderId = std::uint64_t;
using Price = std::int32_t;
using Quantity = std::uint32_t;

enum class EventType : std::uint8_t {
  Quote,
  Add,
  Cancel,
  Modify,
  Execute,
  Gap,
  Malformed,
};

enum class MessageClass : std::uint8_t {
  Quote,
  Order,
  Trade,
  Control,
};

enum class Side : std::uint8_t {
  Buy,
  Sell,
  None,
};

enum class ApplyCode : std::uint8_t {
  Applied,
  Malformed,
  SequenceMismatch,
  DuplicateOrderId,
  MissingOrderId,
  InvalidSide,
  InvalidPrice,
  InvalidQuantity,
  InsufficientCapacity,
  InvalidGap,
};

struct Event {
  Sequence sequence{};
  OrderId order_id{};
  std::uint64_t auxiliary{};
  Price price{};
  Quantity quantity{};
  EventType type{EventType::Malformed};
  MessageClass message_class{MessageClass::Control};
  Side side{Side::None};
  std::uint8_t reserved{};

  constexpr bool operator==(const Event&) const noexcept = default;

  static Event quote(Sequence, Side, Price, Quantity) noexcept;
  static Event add(Sequence, OrderId, Side, Price, Quantity) noexcept;
  static Event cancel(Sequence, OrderId) noexcept;
  static Event modify(Sequence, OrderId, Price, Quantity) noexcept;
  static Event execute(Sequence, OrderId, Quantity) noexcept;
  static Event gap(Sequence expected, Sequence observed) noexcept;
  static Event malformed(std::uint64_t input_hash) noexcept;
};

struct Trade {
  Sequence sequence{};
  OrderId maker_id{};
  OrderId taker_id{};
  Price price{};
  Quantity quantity{};

  constexpr bool operator==(const Trade&) const noexcept = default;
};

struct ApplyOutcome {
  ApplyCode code{ApplyCode::Applied};
  Quantity executed_quantity{};
  std::uint32_t trade_count{};
  Quantity remaining_quantity{};
};

}  // namespace matching_engine
