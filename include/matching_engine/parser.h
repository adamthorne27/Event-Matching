#pragma once

#include <cstddef>
#include <iosfwd>
#include <string_view>
#include <vector>

#include "matching_engine/event.h"

namespace matching_engine {

struct ParsedLine {
  Event event;
  std::size_t line_number{};
  ApplyCode parse_code{};
};

ParsedLine parse_line(std::string_view line,
                      std::size_t line_number) noexcept;
std::vector<ParsedLine> parse_stream(std::istream& input);

}  // namespace matching_engine
