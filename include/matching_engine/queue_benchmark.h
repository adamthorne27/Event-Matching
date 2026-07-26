#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "matching_engine/benchmark.h"

namespace matching_engine {

struct alignas(64) QueuePayload {
  std::uint64_t global_id{};
  std::uint64_t enqueued_ns{};
  std::uint64_t child_seed{};
  std::uint32_t producer{};
  std::uint32_t sequence{};
  std::array<std::byte, 32> padding{};
};
static_assert(sizeof(QueuePayload) == 64);

struct QueueVariantResult {
  std::string name;
  std::string topology;
  std::string memory_order;
  std::uint32_t producer_count{};
  std::vector<std::uint64_t> child_seeds;
  BenchmarkReport report;
  bool attempts_reconcile{};
  bool delivery_reconciles{};
  bool exact_once{};
  bool per_producer_order{};
};

std::vector<QueueVariantResult> run_all_queue_variants(
    const BenchmarkOptions& options);

}  // namespace matching_engine
