#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "matching_engine/replay.h"

namespace matching_engine {

struct WorkloadConfig {
  std::uint64_t seed{42};
  std::size_t messages{1'000'000};
  BookConfig book{9'900, 10'100, 65'536};
  std::uint32_t quote_percent{40};
  std::uint32_t add_percent{25};
  std::uint32_t cancel_percent{10};
  std::uint32_t modify_percent{10};
  std::uint32_t execute_percent{15};
  std::uint32_t aggressive_add_percent{20};
};

struct GeneratedWorkload {
  std::vector<Event> events;
  ReplayCounters expected_classes;
};

GeneratedWorkload generate_workload(const WorkloadConfig& config);

}  // namespace matching_engine
