#pragma once

#include <atomic>

namespace matching_engine {

enum class MemoryOrderMode { AcquireRelease, SequentiallyConsistent };

template <MemoryOrderMode Mode>
struct Orders;

template <>
struct Orders<MemoryOrderMode::AcquireRelease> {
  static constexpr auto relaxed = std::memory_order_relaxed;
  static constexpr auto acquire = std::memory_order_acquire;
  static constexpr auto release = std::memory_order_release;
};

template <>
struct Orders<MemoryOrderMode::SequentiallyConsistent> {
  static constexpr auto relaxed = std::memory_order_seq_cst;
  static constexpr auto acquire = std::memory_order_seq_cst;
  static constexpr auto release = std::memory_order_seq_cst;
};

}  // namespace matching_engine
