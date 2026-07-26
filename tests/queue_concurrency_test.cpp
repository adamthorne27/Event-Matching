#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

#include "matching_engine/memory_order.h"
#include "matching_engine/mpsc_ring.h"
#include "matching_engine/mutex_ring.h"
#include "matching_engine/spsc_ring.h"

using matching_engine::MemoryOrderMode;
using matching_engine::MpscRing;
using matching_engine::MutexRing;
using matching_engine::SpscRing;

namespace {

struct Payload {
  std::uint32_t producer{};
  std::uint32_t sequence{};
};

struct StressConfig {
  std::uint64_t seed{};
  std::uint32_t producers{};
  std::uint32_t count_per_producer{};
  std::size_t queue_capacity{};
};

enum class PopResult { Item, Retry, Drained };

class FalseThenPayloadQueue {
 public:
  explicit FalseThenPayloadQueue(Payload payload) : payload_(payload) {}

  bool try_pop(Payload& item) {
    ++pop_attempts_;
    if (pop_attempts_ == 1U) {
      return false;
    }
    item = payload_;
    return true;
  }

  std::size_t pop_attempts() const noexcept { return pop_attempts_; }

 private:
  Payload payload_;
  std::size_t pop_attempts_{};
};

template <typename Queue>
PopResult try_pop_or_observe_completion(
    Queue& queue, std::atomic<std::uint32_t>& producers_done,
    std::uint32_t producers, Payload& item) {
  if (queue.try_pop(item)) {
    return PopResult::Item;
  }
  if (producers_done.load(std::memory_order_acquire) == producers) {
    return queue.try_pop(item) ? PopResult::Item : PopResult::Drained;
  }
  return PopResult::Retry;
}

template <typename Queue>
void run_exact_once(Queue& queue, const StressConfig& config) {
  SCOPED_TRACE(::testing::Message()
               << "seed=" << config.seed
               << " producers=" << config.producers
               << " count=" << config.count_per_producer
               << " queue_capacity=" << config.queue_capacity);

  const std::uint64_t expected_total =
      std::uint64_t{config.producers} * config.count_per_producer;
  std::barrier start(
      static_cast<std::ptrdiff_t>(config.producers + 1U));
  std::atomic<std::uint32_t> producers_done{0};
  std::vector<std::jthread> workers;
  workers.reserve(config.producers);

  for (std::uint32_t producer = 0; producer < config.producers; ++producer) {
    workers.emplace_back([&, producer] {
      start.arrive_and_wait();
      for (std::uint32_t sequence = 0;
           sequence < config.count_per_producer;) {
        if (queue.try_push(Payload{producer, sequence})) {
          ++sequence;
        }
      }
      producers_done.fetch_add(1U, std::memory_order_release);
    });
  }

  std::vector<std::uint32_t> next(config.producers, 0);
  std::vector<std::uint8_t> seen(
      static_cast<std::size_t>(expected_total), 0);
  bool invalid_payload = false;
  bool duplicate_payload = false;
  bool order_mismatch = false;
  Payload first_invalid{};
  Payload first_duplicate{};
  Payload first_out_of_order{};
  std::uint32_t first_expected_sequence{};
  std::uint64_t consumed = 0;

  start.arrive_and_wait();
  for (;;) {
    Payload item;
    const PopResult pop_result = try_pop_or_observe_completion(
        queue, producers_done, config.producers, item);
    if (pop_result == PopResult::Retry) {
      continue;
    }
    if (pop_result == PopResult::Drained) {
      break;
    }

    ++consumed;
    if (item.producer >= config.producers ||
        item.sequence >= config.count_per_producer) {
      if (!invalid_payload) {
        first_invalid = item;
      }
      invalid_payload = true;
      continue;
    }

    const std::size_t seen_index =
        static_cast<std::size_t>(item.producer) *
            config.count_per_producer +
        item.sequence;
    if (seen[seen_index] != 0U) {
      if (!duplicate_payload) {
        first_duplicate = item;
      }
      duplicate_payload = true;
    } else {
      seen[seen_index] = 1U;
    }

    if (item.sequence != next[item.producer]) {
      if (!order_mismatch) {
        first_out_of_order = item;
        first_expected_sequence = next[item.producer];
      }
      order_mismatch = true;
    } else {
      ++next[item.producer];
    }
  }

  workers.clear();
  const std::uint64_t unique_payloads = static_cast<std::uint64_t>(
      std::count(seen.begin(), seen.end(), std::uint8_t{1}));

  EXPECT_EQ(consumed, expected_total);
  EXPECT_EQ(unique_payloads, expected_total);
  EXPECT_FALSE(invalid_payload)
      << "first invalid producer=" << first_invalid.producer
      << " sequence=" << first_invalid.sequence;
  EXPECT_FALSE(duplicate_payload)
      << "first duplicate producer=" << first_duplicate.producer
      << " sequence=" << first_duplicate.sequence;
  EXPECT_FALSE(order_mismatch)
      << "first out-of-order producer=" << first_out_of_order.producer
      << " expected_sequence=" << first_expected_sequence
      << " observed_sequence=" << first_out_of_order.sequence;
  for (std::uint32_t producer = 0; producer < config.producers; ++producer) {
    EXPECT_EQ(next[producer], config.count_per_producer)
        << "producer=" << producer;
  }
}

constexpr std::uint64_t kSeed = 42;
constexpr std::uint32_t kCountPerProducer = 25'000;
constexpr std::size_t kQueueCapacity = 64;

template <typename Queue>
void run_spsc() {
  constexpr StressConfig config{
      .seed = kSeed,
      .producers = 1,
      .count_per_producer = kCountPerProducer,
      .queue_capacity = kQueueCapacity,
  };
  Queue queue(config.queue_capacity);
  run_exact_once(queue, config);
}

template <typename Queue>
void run_four_producer_mpsc() {
  constexpr StressConfig config{
      .seed = kSeed,
      .producers = 4,
      .count_per_producer = kCountPerProducer,
      .queue_capacity = kQueueCapacity,
  };
  Queue queue(config.queue_capacity);
  run_exact_once(queue, config);
}

using SpscAcquireRelease =
    SpscRing<Payload, MemoryOrderMode::AcquireRelease>;
using SpscSequentiallyConsistent =
    SpscRing<Payload, MemoryOrderMode::SequentiallyConsistent>;
using MpscAcquireRelease =
    MpscRing<Payload, MemoryOrderMode::AcquireRelease>;
using MpscSequentiallyConsistent =
    MpscRing<Payload, MemoryOrderMode::SequentiallyConsistent>;
using Mutex = MutexRing<Payload>;

}  // namespace

TEST(QueueConcurrencyTest,
     CompletionObservationRetriesPopBeforeDeclaringDrain) {
  constexpr Payload expected{7, 11};
  FalseThenPayloadQueue queue(expected);
  std::atomic<std::uint32_t> producers_done{1};
  Payload actual;

  EXPECT_EQ(try_pop_or_observe_completion(queue, producers_done, 1, actual),
            PopResult::Item);
  EXPECT_EQ(queue.pop_attempts(), 2U);
  EXPECT_EQ(actual.producer, expected.producer);
  EXPECT_EQ(actual.sequence, expected.sequence);
}

TEST(QueueConcurrencyTest, SpscAcquireReleasePreservesExactFifo) {
  run_spsc<SpscAcquireRelease>();
}

TEST(QueueConcurrencyTest, SpscSequentiallyConsistentPreservesExactFifo) {
  run_spsc<SpscSequentiallyConsistent>();
}

TEST(QueueConcurrencyTest,
     MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder) {
  run_four_producer_mpsc<MpscAcquireRelease>();
}

TEST(QueueConcurrencyTest,
     MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder) {
  run_four_producer_mpsc<MpscSequentiallyConsistent>();
}

TEST(QueueConcurrencyTest,
     FourProducerMutexDeliversEachPayloadOnceInProducerOrder) {
  run_four_producer_mpsc<Mutex>();
}
