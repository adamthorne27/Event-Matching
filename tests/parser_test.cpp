#include <gtest/gtest.h>

#include <cstdint>
#include <sstream>
#include <string_view>
#include <vector>

#include "matching_engine/fnv1a.h"
#include "matching_engine/parser.h"

using namespace matching_engine;

namespace {

std::uint64_t malformed_hash(std::string_view line,
                             std::size_t line_number) {
  Fnv1a64 hash;
  for (const char byte : line) {
    hash.add_u8(static_cast<std::uint8_t>(
        static_cast<unsigned char>(byte)));
  }
  hash.add_u64(static_cast<std::uint64_t>(line_number));
  return hash.value();
}

}  // namespace

TEST(ParserTest, ParsesEveryValidShape) {
  EXPECT_EQ(parse_line("Q,1,B,10000,7", 1).event,
            Event::quote(1, Side::Buy, 10'000, 7));
  EXPECT_EQ(parse_line("A,2,42,S,10001,5", 2).event,
            Event::add(2, 42, Side::Sell, 10'001, 5));
  EXPECT_EQ(parse_line("C,3,42", 3).event, Event::cancel(3, 42));
  EXPECT_EQ(parse_line("M,4,42,10002,6", 4).event,
            Event::modify(4, 42, 10'002, 6));
  EXPECT_EQ(parse_line("E,5,42,3", 5).event,
            Event::execute(5, 42, 3));
  EXPECT_EQ(parse_line("G,7,10", 6).event, Event::gap(7, 10));

  EXPECT_EQ(parse_line("Q,1,S,-100,0", 7).event,
            Event::quote(1, Side::Sell, -100, 0));
  EXPECT_EQ(parse_line("A,1,0,B,0,0", 8).event,
            Event::add(1, 0, Side::Buy, 0, 0));
}

TEST(ParserTest, ReportsAppliedForSyntacticallyValidInput) {
  const ParsedLine parsed = parse_line("A,1,42,B,10001,5", 11);

  EXPECT_EQ(parsed.parse_code, ApplyCode::Applied);
  EXPECT_EQ(parsed.line_number, 11U);
}

TEST(ParserTest, RequiresExactFieldCountsAndCompleteNumericTokens) {
  const std::vector<std::string_view> malformed{
      "Q,1,B,100,1,extra",
      "A,1,42,B,100",
      "C,1,42,",
      "M,1,42,100,1,extra",
      "E,1,42",
      "G,1,2,3",
      " A,1,42,B,100,1",
      "A,1,42,B,100,1 ",
      "A,1x,42,B,100,1",
      "A,1,42,X,100,1",
      "X,1,42",
  };

  for (const std::string_view line : malformed) {
    SCOPED_TRACE(line);
    const ParsedLine parsed = parse_line(line, 3);
    EXPECT_EQ(parsed.event.type, EventType::Malformed);
    EXPECT_EQ(parsed.parse_code, ApplyCode::Malformed);
  }
}

TEST(ParserTest, RejectsOutOfRangeIntegers) {
  const std::vector<std::string_view> malformed{
      "Q,18446744073709551616,B,100,1",
      "Q,1,B,2147483648,1",
      "Q,1,B,100,4294967296",
      "A,1,18446744073709551616,B,100,1",
      "G,1,18446744073709551616",
  };

  for (const std::string_view line : malformed) {
    SCOPED_TRACE(line);
    EXPECT_EQ(parse_line(line, 4).event.type, EventType::Malformed);
  }
}

TEST(ParserTest, HashesOriginalMalformedBytesAndLineNumber) {
  constexpr std::string_view line{"A,broken"};
  const ParsedLine first = parse_line(line, 9);
  const ParsedLine repeated = parse_line(line, 9);
  const ParsedLine other_line = parse_line(line, 10);
  const ParsedLine other_bytes = parse_line("A,BROKEN", 9);

  ASSERT_EQ(first.event.type, EventType::Malformed);
  EXPECT_EQ(first.event.auxiliary, malformed_hash(line, 9));
  EXPECT_EQ(first.event.auxiliary, repeated.event.auxiliary);
  EXPECT_NE(first.event.auxiliary, other_line.event.auxiliary);
  EXPECT_NE(first.event.auxiliary, other_bytes.event.auxiliary);
  EXPECT_EQ(first.line_number, 9U);
  EXPECT_EQ(first.parse_code, ApplyCode::Malformed);
}

TEST(ParserTest, StreamSkipsCommentsAndPreservesPhysicalLineNumbers) {
  std::istringstream input{
      "# matching_engine_replay_v1\n"
      "A,1,42,B,10001,5\n"
      "\n"
      "G,2,4\n"};

  const std::vector<ParsedLine> parsed = parse_stream(input);

  ASSERT_EQ(parsed.size(), 3U);
  EXPECT_EQ(parsed[0].event, Event::add(1, 42, Side::Buy, 10'001, 5));
  EXPECT_EQ(parsed[0].line_number, 2U);
  EXPECT_EQ(parsed[1].event.type, EventType::Malformed);
  EXPECT_EQ(parsed[1].line_number, 3U);
  EXPECT_EQ(parsed[2].event, Event::gap(2, 4));
  EXPECT_EQ(parsed[2].line_number, 4U);
}
