#include <gtest/gtest.h>

#include <cstdint>
#include <type_traits>

#include "matching_engine/event.h"
#include "matching_engine/fnv1a.h"

using namespace matching_engine;

TEST(EventTest, IsFixedSizeAndTriviallyCopyable) {
  static_assert(std::is_trivially_copyable_v<Event>);
  EXPECT_LE(sizeof(Event), 64U);
}

TEST(EventTest, FactoriesSetCanonicalFields) {
  EXPECT_EQ(Event::quote(1, Side::Buy, 10'001, 5),
            (Event{1, 0, 0, 10'001, 5, EventType::Quote,
                   MessageClass::Quote, Side::Buy, 0}));
  EXPECT_EQ(Event::add(2, 42, Side::Sell, 10'002, 6),
            (Event{2, 42, 0, 10'002, 6, EventType::Add,
                   MessageClass::Order, Side::Sell, 0}));
  EXPECT_EQ(Event::cancel(3, 42),
            (Event{3, 42, 0, 0, 0, EventType::Cancel,
                   MessageClass::Order, Side::None, 0}));
  EXPECT_EQ(Event::modify(4, 42, 10'003, 7),
            (Event{4, 42, 0, 10'003, 7, EventType::Modify,
                   MessageClass::Order, Side::None, 0}));
  EXPECT_EQ(Event::execute(5, 42, 3),
            (Event{5, 42, 0, 0, 3, EventType::Execute,
                   MessageClass::Trade, Side::None, 0}));
  EXPECT_EQ(Event::gap(6, 9),
            (Event{6, 0, 9, 0, 0, EventType::Gap,
                   MessageClass::Control, Side::None, 0}));
  EXPECT_EQ(Event::malformed(1234),
            (Event{0, 0, 1234, 0, 0, EventType::Malformed,
                   MessageClass::Control, Side::None, 0}));
}

TEST(EventTest, FnvIntegerEncodingUsesLowToHighBytes) {
  Fnv1a64 expected32;
  expected32.add_u8(0x04);
  expected32.add_u8(0x03);
  expected32.add_u8(0x02);
  expected32.add_u8(0x01);

  Fnv1a64 actual32;
  actual32.add_u32(0x01020304U);
  EXPECT_EQ(actual32.value(), expected32.value());

  Fnv1a64 expected64;
  expected64.add_u8(0x08);
  expected64.add_u8(0x07);
  expected64.add_u8(0x06);
  expected64.add_u8(0x05);
  expected64.add_u8(0x04);
  expected64.add_u8(0x03);
  expected64.add_u8(0x02);
  expected64.add_u8(0x01);

  Fnv1a64 actual64;
  actual64.add_u64(0x0102030405060708ULL);
  EXPECT_EQ(actual64.value(), expected64.value());
}

TEST(EventTest, CanonicalHashIgnoresObjectPadding) {
  Event a = Event::add(7, 42, Side::Buy, 10'001, 50);
  Event b = Event::add(7, 42, Side::Buy, 10'001, 50);
  EXPECT_EQ(hash_event(a), hash_event(b));
  b.quantity = 51;
  EXPECT_NE(hash_event(a), hash_event(b));
}

TEST(EventTest, CanonicalHashUsesSemanticFieldsInDeclarationOrder) {
  Event event = Event::add(7, 42, Side::Buy, 10'001, 50);

  Fnv1a64 expected;
  expected.add_u64(event.sequence);
  expected.add_u64(event.order_id);
  expected.add_u64(event.auxiliary);
  expected.add_u32(static_cast<std::uint32_t>(event.price));
  expected.add_u32(event.quantity);
  expected.add_u8(static_cast<std::uint8_t>(event.type));
  expected.add_u8(static_cast<std::uint8_t>(event.message_class));
  expected.add_u8(static_cast<std::uint8_t>(event.side));

  EXPECT_EQ(hash_event(event), expected.value());
}
