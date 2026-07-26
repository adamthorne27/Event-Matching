#include "matching_engine/parser.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <istream>
#include <string>
#include <system_error>

#include "matching_engine/fnv1a.h"

namespace matching_engine {
namespace {

constexpr std::size_t kMaximumFields = 6;

struct Fields {
  std::array<std::string_view, kMaximumFields> values{};
  std::size_t count{};
  bool overflow{};
};

Fields split_fields(std::string_view line) noexcept {
  Fields fields;
  std::size_t begin = 0;
  while (true) {
    if (fields.count == fields.values.size()) {
      fields.overflow = true;
      return fields;
    }

    const std::size_t comma = line.find(',', begin);
    const std::size_t length =
        comma == std::string_view::npos ? line.size() - begin : comma - begin;
    fields.values[fields.count] = line.substr(begin, length);
    ++fields.count;

    if (comma == std::string_view::npos) {
      return fields;
    }
    begin = comma + 1U;
  }
}

template <typename Integer>
bool parse_integer(std::string_view field, Integer& value) noexcept {
  if (field.empty()) {
    return false;
  }
  const char* const end = field.data() + field.size();
  const std::from_chars_result result =
      std::from_chars(field.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end;
}

bool parse_side(std::string_view field, Side& side) noexcept {
  if (field == "B") {
    side = Side::Buy;
    return true;
  }
  if (field == "S") {
    side = Side::Sell;
    return true;
  }
  return false;
}

ParsedLine malformed_line(std::string_view line,
                          std::size_t line_number) noexcept {
  Fnv1a64 hash;
  for (const char byte : line) {
    hash.add_u8(static_cast<std::uint8_t>(
        static_cast<unsigned char>(byte)));
  }
  hash.add_u64(static_cast<std::uint64_t>(line_number));
  return ParsedLine{Event::malformed(hash.value()), line_number,
                    ApplyCode::Malformed};
}

ParsedLine parsed_event(Event event, std::size_t line_number) noexcept {
  return ParsedLine{event, line_number, ApplyCode::Applied};
}

}  // namespace

ParsedLine parse_line(std::string_view line,
                      std::size_t line_number) noexcept {
  const Fields fields = split_fields(line);
  if (fields.overflow || fields.count == 0) {
    return malformed_line(line, line_number);
  }

  Sequence sequence{};
  OrderId order_id{};
  Price price{};
  Quantity quantity{};
  Side side{Side::None};

  if (fields.values[0] == "Q" && fields.count == 5 &&
      parse_integer(fields.values[1], sequence) &&
      parse_side(fields.values[2], side) &&
      parse_integer(fields.values[3], price) &&
      parse_integer(fields.values[4], quantity)) {
    return parsed_event(Event::quote(sequence, side, price, quantity),
                        line_number);
  }

  if (fields.values[0] == "A" && fields.count == 6 &&
      parse_integer(fields.values[1], sequence) &&
      parse_integer(fields.values[2], order_id) &&
      parse_side(fields.values[3], side) &&
      parse_integer(fields.values[4], price) &&
      parse_integer(fields.values[5], quantity)) {
    return parsed_event(
        Event::add(sequence, order_id, side, price, quantity), line_number);
  }

  if (fields.values[0] == "C" && fields.count == 3 &&
      parse_integer(fields.values[1], sequence) &&
      parse_integer(fields.values[2], order_id)) {
    return parsed_event(Event::cancel(sequence, order_id), line_number);
  }

  if (fields.values[0] == "M" && fields.count == 5 &&
      parse_integer(fields.values[1], sequence) &&
      parse_integer(fields.values[2], order_id) &&
      parse_integer(fields.values[3], price) &&
      parse_integer(fields.values[4], quantity)) {
    return parsed_event(
        Event::modify(sequence, order_id, price, quantity), line_number);
  }

  if (fields.values[0] == "E" && fields.count == 4 &&
      parse_integer(fields.values[1], sequence) &&
      parse_integer(fields.values[2], order_id) &&
      parse_integer(fields.values[3], quantity)) {
    return parsed_event(Event::execute(sequence, order_id, quantity),
                        line_number);
  }

  Sequence observed{};
  if (fields.values[0] == "G" && fields.count == 3 &&
      parse_integer(fields.values[1], sequence) &&
      parse_integer(fields.values[2], observed)) {
    return parsed_event(Event::gap(sequence, observed), line_number);
  }

  return malformed_line(line, line_number);
}

std::vector<ParsedLine> parse_stream(std::istream& input) {
  std::vector<ParsedLine> parsed;
  std::string line;
  std::size_t line_number = 0;
  while (std::getline(input, line)) {
    ++line_number;
    if (!line.empty() && line.front() == '#') {
      continue;
    }
    parsed.push_back(parse_line(line, line_number));
  }
  return parsed;
}

}  // namespace matching_engine
