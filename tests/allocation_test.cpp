#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>

#include "matching_engine/memory_order.h"
#include "matching_engine/replay.h"
#include "matching_engine/spsc_ring.h"
#include "matching_engine/workload.h"

namespace {

std::atomic<bool> g_count_allocations{false};
std::atomic<std::size_t> g_allocation_count{0};

void record_allocation() noexcept {
  if (g_count_allocations.load(std::memory_order_relaxed)) {
    g_allocation_count.fetch_add(1U, std::memory_order_relaxed);
  }
}

void* allocate_unaligned(std::size_t size) {
  void* const allocation = std::malloc(size == 0U ? 1U : size);
  if (allocation == nullptr) {
    throw std::bad_alloc();
  }
  record_allocation();
  return allocation;
}

void* allocate_aligned(std::size_t size, std::align_val_t alignment) {
  const std::size_t alignment_value = static_cast<std::size_t>(alignment);
  const std::size_t nonzero_size = size == 0U ? 1U : size;
  if (nonzero_size >
      std::numeric_limits<std::size_t>::max() - (alignment_value - 1U)) {
    throw std::bad_alloc();
  }
  const std::size_t aligned_size =
      ((nonzero_size + alignment_value - 1U) / alignment_value) *
      alignment_value;
  void* const allocation = std::aligned_alloc(alignment_value, aligned_size);
  if (allocation == nullptr) {
    throw std::bad_alloc();
  }
  record_allocation();
  return allocation;
}

void reset_allocation_count() noexcept {
  g_allocation_count.store(0U, std::memory_order_relaxed);
}

void enable_allocation_counting(bool enabled) noexcept {
  g_count_allocations.store(enabled, std::memory_order_relaxed);
}

std::size_t allocation_count() noexcept {
  return g_allocation_count.load(std::memory_order_relaxed);
}

}  // namespace

void* operator new(std::size_t size) { return allocate_unaligned(size); }

void* operator new[](std::size_t size) { return allocate_unaligned(size); }

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
  try {
    return ::operator new(size);
  } catch (...) {
    return nullptr;
  }
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
  try {
    return ::operator new[](size);
  } catch (...) {
    return nullptr;
  }
}

void* operator new(std::size_t size, std::align_val_t alignment) {
  return allocate_aligned(size, alignment);
}

void* operator new[](std::size_t size, std::align_val_t alignment) {
  return allocate_aligned(size, alignment);
}

void* operator new(std::size_t size, std::align_val_t alignment,
                   const std::nothrow_t&) noexcept {
  try {
    return ::operator new(size, alignment);
  } catch (...) {
    return nullptr;
  }
}

void* operator new[](std::size_t size, std::align_val_t alignment,
                     const std::nothrow_t&) noexcept {
  try {
    return ::operator new[](size, alignment);
  } catch (...) {
    return nullptr;
  }
}

void operator delete(void* allocation) noexcept { std::free(allocation); }

void operator delete[](void* allocation) noexcept { std::free(allocation); }

void operator delete(void* allocation, std::size_t) noexcept {
  std::free(allocation);
}

void operator delete[](void* allocation, std::size_t) noexcept {
  std::free(allocation);
}

void operator delete(void* allocation, const std::nothrow_t&) noexcept {
  std::free(allocation);
}

void operator delete[](void* allocation, const std::nothrow_t&) noexcept {
  std::free(allocation);
}

void operator delete(void* allocation, std::align_val_t) noexcept {
  std::free(allocation);
}

void operator delete[](void* allocation, std::align_val_t) noexcept {
  std::free(allocation);
}

void operator delete(void* allocation, std::size_t,
                     std::align_val_t) noexcept {
  std::free(allocation);
}

void operator delete[](void* allocation, std::size_t,
                       std::align_val_t) noexcept {
  std::free(allocation);
}

void operator delete(void* allocation, std::align_val_t,
                     const std::nothrow_t&) noexcept {
  std::free(allocation);
}

void operator delete[](void* allocation, std::align_val_t,
                       const std::nothrow_t&) noexcept {
  std::free(allocation);
}

namespace {

using matching_engine::ApplyCode;
using matching_engine::Event;
using matching_engine::GeneratedWorkload;
using matching_engine::MemoryOrderMode;
using matching_engine::ReplayConfig;
using matching_engine::ReplayEngine;
using matching_engine::SpscRing;
using matching_engine::Trade;
using matching_engine::TradeBuffer;
using matching_engine::WorkloadConfig;
using matching_engine::generate_workload;

constexpr std::uint64_t kSeed = 42;
constexpr std::size_t kMessageCount = 10'000;
constexpr std::size_t kQueueCapacity = 64;

}  // namespace

TEST(AllocationTest, WarmedReplayAndQueuePathPerformsZeroHeapAllocations) {
  const WorkloadConfig workload_config{
      .seed = kSeed,
      .messages = kMessageCount,
  };
  const ReplayConfig replay_config{
      .book = workload_config.book,
      .initial_sequence = 1,
      .seed = workload_config.seed,
  };

  const GeneratedWorkload warm_workload = generate_workload(workload_config);
  ReplayEngine warm_engine(replay_config);
  SpscRing<Event, MemoryOrderMode::AcquireRelease> warm_queue(kQueueCapacity);
  bool warm_failed = false;
  for (const Event& event : warm_workload.events) {
    if (warm_engine.process(event, nullptr).apply.code != ApplyCode::Applied) {
      warm_failed = true;
    }
    Event popped;
    if (!warm_queue.try_push(event) || !warm_queue.try_pop(popped) ||
        popped != event) {
      warm_failed = true;
    }
  }
  ASSERT_FALSE(warm_failed);

  const GeneratedWorkload measured_workload =
      generate_workload(workload_config);
  ASSERT_FALSE(measured_workload.events.empty());
  ASSERT_EQ(measured_workload.events.front().sequence,
            replay_config.initial_sequence);

  ReplayEngine measured_engine(replay_config);
  SpscRing<Event, MemoryOrderMode::AcquireRelease> measured_queue(
      kQueueCapacity);
  std::vector<Trade> measured_trade_storage(
      workload_config.book.max_orders);
  TradeBuffer measured_trades{
      measured_trade_storage.data(), measured_trade_storage.size()};
  std::vector<std::uint64_t> measured_latency_storage(
      measured_workload.events.size());

  bool engine_failed = false;
  bool queue_failed = false;
  reset_allocation_count();
  enable_allocation_counting(true);
  for (std::size_t index = 0; index < measured_workload.events.size();
       ++index) {
    const Event& event = measured_workload.events[index];
    const auto outcome = measured_engine.process(event, &measured_trades);
    measured_latency_storage[index] = outcome.expected_after;
    if (outcome.apply.code != ApplyCode::Applied ||
        outcome.expected_before != event.sequence ||
        measured_trades.overflow) {
      engine_failed = true;
    }
  }
  for (const Event& event : measured_workload.events) {
    while (!measured_queue.try_push(event)) {
    }
    Event popped;
    while (!measured_queue.try_pop(popped)) {
    }
    if (popped != event) {
      queue_failed = true;
    }
  }
  enable_allocation_counting(false);
  const std::size_t measured_allocations = allocation_count();

  EXPECT_FALSE(engine_failed);
  EXPECT_FALSE(queue_failed);
  EXPECT_EQ(measured_latency_storage.back(),
            replay_config.initial_sequence + kMessageCount);
  EXPECT_EQ(measured_allocations, 0U);
}
