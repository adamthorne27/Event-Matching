#include "matching_engine/event.h"

namespace matching_engine {

Event Event::quote(Sequence sequence, Side side, Price price,
                   Quantity quantity) noexcept {
  Event event{};
  event.sequence = sequence;
  event.price = price;
  event.quantity = quantity;
  event.type = EventType::Quote;
  event.message_class = MessageClass::Quote;
  event.side = side;
  return event;
}

Event Event::add(Sequence sequence, OrderId order_id, Side side, Price price,
                 Quantity quantity) noexcept {
  Event event{};
  event.sequence = sequence;
  event.order_id = order_id;
  event.price = price;
  event.quantity = quantity;
  event.type = EventType::Add;
  event.message_class = MessageClass::Order;
  event.side = side;
  return event;
}

Event Event::cancel(Sequence sequence, OrderId order_id) noexcept {
  Event event{};
  event.sequence = sequence;
  event.order_id = order_id;
  event.type = EventType::Cancel;
  event.message_class = MessageClass::Order;
  return event;
}

Event Event::modify(Sequence sequence, OrderId order_id, Price price,
                    Quantity quantity) noexcept {
  Event event{};
  event.sequence = sequence;
  event.order_id = order_id;
  event.price = price;
  event.quantity = quantity;
  event.type = EventType::Modify;
  event.message_class = MessageClass::Order;
  return event;
}

Event Event::execute(Sequence sequence, OrderId order_id,
                     Quantity quantity) noexcept {
  Event event{};
  event.sequence = sequence;
  event.order_id = order_id;
  event.quantity = quantity;
  event.type = EventType::Execute;
  event.message_class = MessageClass::Trade;
  return event;
}

Event Event::gap(Sequence expected, Sequence observed) noexcept {
  Event event{};
  event.sequence = expected;
  event.auxiliary = observed;
  event.type = EventType::Gap;
  event.message_class = MessageClass::Control;
  return event;
}

Event Event::malformed(std::uint64_t input_hash) noexcept {
  Event event{};
  event.auxiliary = input_hash;
  event.type = EventType::Malformed;
  event.message_class = MessageClass::Control;
  return event;
}

}  // namespace matching_engine
