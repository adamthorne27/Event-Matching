#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "matching_engine/memory_order.h"
#include "matching_engine/mpsc_ring.h"
#include "matching_engine/mutex_ring.h"
#include "matching_engine/spsc_ring.h"

using matching_engine::MemoryOrderMode;
using matching_engine::MpscRing;
using matching_engine::MutexRing;
using matching_engine::Orders;
using matching_engine::SpscRing;

static_assert(Orders<MemoryOrderMode::AcquireRelease>::relaxed ==
              std::memory_order_relaxed);
static_assert(Orders<MemoryOrderMode::AcquireRelease>::acquire ==
              std::memory_order_acquire);
static_assert(Orders<MemoryOrderMode::AcquireRelease>::release ==
              std::memory_order_release);
static_assert(Orders<MemoryOrderMode::SequentiallyConsistent>::relaxed ==
              std::memory_order_seq_cst);
static_assert(Orders<MemoryOrderMode::SequentiallyConsistent>::acquire ==
              std::memory_order_seq_cst);
static_assert(Orders<MemoryOrderMode::SequentiallyConsistent>::release ==
              std::memory_order_seq_cst);

namespace {

template <typename Queue>
void verify_bounded_fifo(Queue& queue) {
  ASSERT_EQ(queue.capacity(), 8U);
  (void)queue.lock_free();

  std::uint64_t value{};
  EXPECT_FALSE(queue.try_pop(value));

  for (std::uint64_t expected = 0; expected < queue.capacity(); ++expected) {
    ASSERT_TRUE(queue.try_push(expected));
  }
  EXPECT_FALSE(queue.try_push(99));

  for (std::uint64_t expected = 0; expected < queue.capacity() / 2U;
       ++expected) {
    ASSERT_TRUE(queue.try_pop(value));
    EXPECT_EQ(value, expected);
  }
  for (std::uint64_t pushed = queue.capacity();
       pushed < queue.capacity() + queue.capacity() / 2U; ++pushed) {
    ASSERT_TRUE(queue.try_push(pushed));
  }
  EXPECT_FALSE(queue.try_push(99));

  for (std::uint64_t expected = queue.capacity();
       expected < queue.capacity() + queue.capacity(); ++expected) {
    ASSERT_TRUE(queue.try_pop(value));
    EXPECT_EQ(value, expected - queue.capacity() / 2U);
  }
  EXPECT_FALSE(queue.try_pop(value));

  std::uint64_t next = 100;
  for (std::size_t phase = 0; phase < 32U; ++phase) {
    const std::uint64_t first = next;
    for (std::size_t index = 0; index < queue.capacity(); ++index) {
      ASSERT_TRUE(queue.try_push(next));
      ++next;
    }
    EXPECT_FALSE(queue.try_push(next));
    for (std::size_t index = 0; index < queue.capacity(); ++index) {
      ASSERT_TRUE(queue.try_pop(value));
      EXPECT_EQ(value, first + index);
    }
    EXPECT_FALSE(queue.try_pop(value));
  }
}

template <typename Queue>
void verify_variant(const char* name) {
  SCOPED_TRACE(name);
  Queue queue(8);
  verify_bounded_fifo(queue);
}

template <typename Queue>
void verify_constructor_validation(const char* name) {
  SCOPED_TRACE(name);
  for (const std::size_t invalid_capacity : {0U, 1U, 3U, 6U}) {
    EXPECT_THROW((void)Queue(invalid_capacity), std::invalid_argument)
        << "capacity=" << invalid_capacity;
  }

  Queue queue(2);
  EXPECT_EQ(queue.capacity(), 2U);
}

using SpscAcquireRelease =
    SpscRing<std::uint64_t, MemoryOrderMode::AcquireRelease>;
using SpscSequentiallyConsistent =
    SpscRing<std::uint64_t, MemoryOrderMode::SequentiallyConsistent>;
using MpscAcquireRelease =
    MpscRing<std::uint64_t, MemoryOrderMode::AcquireRelease>;
using MpscSequentiallyConsistent =
    MpscRing<std::uint64_t, MemoryOrderMode::SequentiallyConsistent>;
using Mutex = MutexRing<std::uint64_t>;

}  // namespace

TEST(QueueUnitTest, AllVariantsHaveSameBoundedWraparoundContract) {
  verify_variant<SpscAcquireRelease>("spsc acquire/release");
  verify_variant<SpscSequentiallyConsistent>("spsc sequentially consistent");
  verify_variant<MpscAcquireRelease>("mpsc acquire/release");
  verify_variant<MpscSequentiallyConsistent>("mpsc sequentially consistent");
  verify_variant<Mutex>("mutex");
}

TEST(QueueUnitTest, AllVariantsRejectInvalidCapacities) {
  verify_constructor_validation<SpscAcquireRelease>("spsc acquire/release");
  verify_constructor_validation<SpscSequentiallyConsistent>(
      "spsc sequentially consistent");
  verify_constructor_validation<MpscAcquireRelease>("mpsc acquire/release");
  verify_constructor_validation<MpscSequentiallyConsistent>(
      "mpsc sequentially consistent");
  verify_constructor_validation<Mutex>("mutex");
}

TEST(QueueUnitTest, ReportsRuntimeLockFreeMetadata) {
  SpscAcquireRelease spsc(8);
  MpscAcquireRelease mpsc(8);
  Mutex mutex(8);

  if constexpr (std::atomic<std::size_t>::is_always_lock_free) {
    EXPECT_TRUE(spsc.lock_free());
    EXPECT_TRUE(mpsc.lock_free());
  }
  EXPECT_FALSE(mutex.lock_free());
}
