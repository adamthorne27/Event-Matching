#include "matching_engine/queue_benchmark.h"

#include <algorithm>
#include <barrier>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "matching_engine/memory_order.h"
#include "matching_engine/mpsc_ring.h"
#include "matching_engine/mutex_ring.h"
#include "matching_engine/spsc_ring.h"

namespace matching_engine {
namespace {

constexpr std::string_view kLatencyDefinition =
    "immediately before each successful queue enqueue attempt through "
    "immediately after queue pop; failed-attempt timestamps are discarded; "
    "every measured payload is sampled";

std::uint64_t steady_now_ns() noexcept {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

std::uint64_t splitmix64(std::uint64_t value) noexcept {
  value += 0x9e3779b97f4a7c15ULL;
  value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
  value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
  return value ^ (value >> 31U);
}

std::vector<std::uint64_t> make_child_seeds(
    std::uint64_t root_seed, std::uint32_t producer_count) {
  std::vector<std::uint64_t> seeds(producer_count);
  for (std::uint32_t producer = 0; producer < producer_count; ++producer) {
    seeds[producer] = splitmix64(root_seed + producer);
  }
  return seeds;
}

struct PhaseLayout {
  std::vector<std::size_t> counts;
  std::vector<std::size_t> offsets;
};

PhaseLayout make_layout(std::size_t total, std::uint32_t producer_count) {
  PhaseLayout layout;
  layout.counts.resize(producer_count);
  layout.offsets.resize(static_cast<std::size_t>(producer_count) + 1U);
  const std::size_t producers = producer_count;
  const std::size_t base = total / producers;
  const std::size_t remainder = total % producers;
  for (std::size_t producer = 0; producer < producers; ++producer) {
    layout.counts[producer] = base + (producer < remainder ? 1U : 0U);
    layout.offsets[producer + 1U] =
        layout.offsets[producer] + layout.counts[producer];
  }
  return layout;
}

void fill_payloads(std::vector<QueuePayload>& payloads,
                   const PhaseLayout& layout,
                   const std::vector<std::uint64_t>& child_seeds) {
  for (std::size_t producer = 0; producer < layout.counts.size();
       ++producer) {
    for (std::size_t sequence = 0; sequence < layout.counts[producer];
         ++sequence) {
      const std::size_t index = layout.offsets[producer] + sequence;
      payloads[index] = QueuePayload{
          .global_id = static_cast<std::uint64_t>(index),
          .enqueued_ns = 0,
          .child_seed = child_seeds[producer],
          .producer = static_cast<std::uint32_t>(producer),
          .sequence = static_cast<std::uint32_t>(sequence),
      };
    }
  }
}

struct PhaseChecks {
  std::vector<std::uint8_t> seen;
  std::vector<std::size_t> next_sequence;
  std::uint64_t unique_count{};
  bool payloads_valid{true};
  bool unique{true};
  bool order{true};
};

void check_payload(const QueuePayload& payload, const PhaseLayout& layout,
                   const std::vector<std::uint64_t>& child_seeds,
                   PhaseChecks& checks) {
  if (payload.producer >= layout.counts.size()) {
    checks.payloads_valid = false;
    checks.order = false;
    return;
  }

  const std::size_t producer = payload.producer;
  const std::size_t sequence = payload.sequence;
  if (sequence >= layout.counts[producer]) {
    checks.payloads_valid = false;
    checks.order = false;
    return;
  }

  const std::size_t expected_global_id =
      layout.offsets[producer] + sequence;
  if (payload.global_id != expected_global_id ||
      payload.global_id >= checks.seen.size() ||
      payload.child_seed != child_seeds[producer]) {
    checks.payloads_valid = false;
  } else {
    const std::size_t global_id =
        static_cast<std::size_t>(payload.global_id);
    if (checks.seen[global_id] != 0U) {
      checks.unique = false;
    } else {
      checks.seen[global_id] = 1U;
      ++checks.unique_count;
    }
  }

  if (sequence != checks.next_sequence[producer]) {
    checks.order = false;
  } else {
    ++checks.next_sequence[producer];
  }
}

bool phase_exact_once(const PhaseChecks& checks, std::size_t total) {
  return checks.payloads_valid && checks.unique &&
         checks.unique_count == total &&
         std::all_of(checks.seen.begin(), checks.seen.end(),
                     [](std::uint8_t value) { return value == 1U; });
}

bool phase_in_order(const PhaseChecks& checks,
                    const PhaseLayout& layout) {
  return checks.order && checks.next_sequence == layout.counts;
}

struct alignas(64) ProducerCounters {
  std::uint64_t push_attempts{};
  std::uint64_t full_responses{};
  std::uint64_t accepted{};
  bool warmup_ok{};
};

struct QueueRunOutcome {
  RunMetrics metrics;
  bool lock_free{};
  bool attempts_reconcile{};
  bool delivery_reconciles{};
  bool exact_once{};
  bool per_producer_order{};
};

template <typename Queue>
QueueRunOutcome run_queue_once(
    const BenchmarkOptions& options, std::uint32_t producer_count,
    const std::vector<std::uint64_t>& child_seeds) {
  const PhaseLayout warmup_layout =
      make_layout(options.warmup, producer_count);
  const PhaseLayout measured_layout =
      make_layout(options.messages, producer_count);
  std::vector<QueuePayload> warmup_payloads(options.warmup);
  std::vector<QueuePayload> measured_payloads(options.messages);
  fill_payloads(warmup_payloads, warmup_layout, child_seeds);
  fill_payloads(measured_payloads, measured_layout, child_seeds);

  Queue queue(options.queue_capacity);
  std::vector<ProducerCounters> producer_counters(producer_count);
  std::vector<std::uint64_t> latency_samples(options.messages);
  PhaseChecks warmup_checks{
      std::vector<std::uint8_t>(options.warmup, 0),
      std::vector<std::size_t>(producer_count, 0)};
  PhaseChecks measured_checks{
      std::vector<std::uint8_t>(options.messages, 0),
      std::vector<std::size_t>(producer_count, 0)};
  std::vector<std::jthread> producers;
  producers.reserve(producer_count);

  std::uint64_t start_ns = 0;
  std::uint64_t end_ns = 0;
  std::size_t warmup_consumed = 0;
  std::size_t measured_consumed = 0;
  bool latency_order_ok = true;
  auto record_start = [&start_ns]() noexcept {
    start_ns = steady_now_ns();
  };
  std::barrier start_barrier(
      static_cast<std::ptrdiff_t>(producer_count + 1U), record_start);

  std::jthread consumer([&] {
    QueuePayload payload;
    while (warmup_consumed < options.warmup) {
      if (!queue.try_pop(payload)) {
        continue;
      }
      check_payload(payload, warmup_layout, child_seeds, warmup_checks);
      ++warmup_consumed;
    }

    start_barrier.arrive_and_wait();
    while (measured_consumed < options.messages) {
      if (!queue.try_pop(payload)) {
        continue;
      }
      const std::uint64_t popped_ns = steady_now_ns();
      if (popped_ns < payload.enqueued_ns) {
        latency_order_ok = false;
        latency_samples[measured_consumed] = 0;
      } else {
        latency_samples[measured_consumed] =
            popped_ns - payload.enqueued_ns;
      }
      check_payload(payload, measured_layout, child_seeds,
                    measured_checks);
      ++measured_consumed;
      if (measured_consumed == options.messages) {
        end_ns = popped_ns;
      }
    }
  });

  for (std::uint32_t producer = 0; producer < producer_count; ++producer) {
    producers.emplace_back([&, producer] {
      ProducerCounters& counters = producer_counters[producer];
      const std::size_t producer_index = producer;
      for (std::size_t sequence = 0;
           sequence < warmup_layout.counts[producer_index]; ++sequence) {
        const QueuePayload& payload = warmup_payloads[
            warmup_layout.offsets[producer_index] + sequence];
        for (;;) {
          ++counters.push_attempts;
          if (queue.try_push(payload)) {
            ++counters.accepted;
            break;
          }
          ++counters.full_responses;
        }
      }
      counters.warmup_ok =
          counters.accepted == warmup_layout.counts[producer_index];
      counters.push_attempts = 0;
      counters.full_responses = 0;
      counters.accepted = 0;

      start_barrier.arrive_and_wait();
      for (std::size_t sequence = 0;
           sequence < measured_layout.counts[producer_index]; ++sequence) {
        QueuePayload& payload = measured_payloads[
            measured_layout.offsets[producer_index] + sequence];
        for (;;) {
          ++counters.push_attempts;
          payload.enqueued_ns = steady_now_ns();
          if (queue.try_push(payload)) {
            ++counters.accepted;
            break;
          }
          ++counters.full_responses;
        }
      }
    });
  }

  for (std::jthread& producer : producers) {
    producer.join();
  }
  consumer.join();

  std::uint64_t push_attempts = 0;
  std::uint64_t full_responses = 0;
  std::uint64_t accepted = 0;
  bool warmup_producers_ok = true;
  for (const ProducerCounters& counters : producer_counters) {
    push_attempts += counters.push_attempts;
    full_responses += counters.full_responses;
    accepted += counters.accepted;
    warmup_producers_ok = warmup_producers_ok && counters.warmup_ok;
  }

  const std::uint64_t expected_messages =
      static_cast<std::uint64_t>(options.messages);
  const std::uint64_t actual_consumed =
      static_cast<std::uint64_t>(measured_consumed);
  const bool warmup_ok =
      warmup_producers_ok && warmup_consumed == options.warmup &&
      phase_exact_once(warmup_checks, options.warmup) &&
      phase_in_order(warmup_checks, warmup_layout);

  QueueRunOutcome outcome;
  outcome.lock_free = queue.lock_free();
  outcome.attempts_reconcile =
      push_attempts == accepted + full_responses;
  outcome.delivery_reconciles =
      accepted == actual_consumed && accepted == expected_messages;
  outcome.exact_once =
      phase_exact_once(measured_checks, options.messages);
  outcome.per_producer_order =
      phase_in_order(measured_checks, measured_layout);

  RunMetrics& metrics = outcome.metrics;
  metrics.processed = expected_messages;
  metrics.accepted = expected_messages;
  metrics.rejected = 0;
  metrics.push_attempts = push_attempts;
  metrics.full_responses = full_responses;
  metrics.consumed = expected_messages;
  metrics.elapsed_ns = end_ns >= start_ns ? end_ns - start_ns : 0;
  metrics.latency = compress_latency_samples(std::move(latency_samples));
  metrics.reconciled =
      outcome.attempts_reconcile && outcome.delivery_reconciles &&
      outcome.exact_once && outcome.per_producer_order && warmup_ok &&
      latency_order_ok && metrics.latency.sample_count == expected_messages &&
      end_ns >= start_ns && metrics.elapsed_ns != 0;
  metrics.invariants_ok =
      outcome.exact_once && outcome.per_producer_order;
  return outcome;
}

template <typename Queue>
QueueVariantResult run_variant(const BenchmarkOptions& options,
                               const Environment& environment,
                               std::string_view name,
                               std::string_view topology,
                               std::string_view memory_order,
                               std::uint32_t producer_count,
                               bool atomic_variant) {
  QueueVariantResult result;
  result.name = name;
  result.topology = topology;
  result.memory_order = memory_order;
  result.producer_count = producer_count;
  result.child_seeds = make_child_seeds(options.seed, producer_count);
  result.attempts_reconcile = true;
  result.delivery_reconciles = true;
  result.exact_once = true;
  result.per_producer_order = true;

  BenchmarkReport& report = result.report;
  report.name = result.name;
  report.latency_definition = kLatencyDefinition;
  report.options = options;
  report.environment = environment;
  report.runs.reserve(options.repetitions);
  report.lock_free = atomic_variant;
  report.reconciled = true;
  report.invariants_ok = true;

  for (std::uint32_t repetition = 0; repetition < options.repetitions;
       ++repetition) {
    QueueRunOutcome outcome = run_queue_once<Queue>(
        options, producer_count, result.child_seeds);
    if (atomic_variant) {
      report.lock_free = report.lock_free && outcome.lock_free;
    }
    result.attempts_reconcile =
        result.attempts_reconcile && outcome.attempts_reconcile;
    result.delivery_reconciles =
        result.delivery_reconciles && outcome.delivery_reconciles;
    result.exact_once = result.exact_once && outcome.exact_once;
    result.per_producer_order =
        result.per_producer_order && outcome.per_producer_order;
    report.reconciled =
        report.reconciled && outcome.metrics.reconciled;
    report.invariants_ok =
        report.invariants_ok && outcome.metrics.invariants_ok;
    report.runs.push_back(std::move(outcome.metrics));
  }
  return result;
}

using SpscAcquireRelease =
    SpscRing<QueuePayload, MemoryOrderMode::AcquireRelease>;
using SpscSequentiallyConsistent =
    SpscRing<QueuePayload, MemoryOrderMode::SequentiallyConsistent>;
using MpscAcquireRelease =
    MpscRing<QueuePayload, MemoryOrderMode::AcquireRelease>;
using MpscSequentiallyConsistent =
    MpscRing<QueuePayload, MemoryOrderMode::SequentiallyConsistent>;
using MutexQueue = MutexRing<QueuePayload>;

}  // namespace

std::vector<QueueVariantResult> run_all_queue_variants(
    const BenchmarkOptions& options) {
  const Environment environment = capture_environment();
  std::vector<QueueVariantResult> results;
  results.reserve(6);
  results.push_back(run_variant<SpscAcquireRelease>(
      options, environment, "spsc_acquire_release", "spsc",
      "acquire_release", 1, true));
  results.push_back(run_variant<SpscSequentiallyConsistent>(
      options, environment, "spsc_seq_cst", "spsc", "seq_cst", 1,
      true));
  results.push_back(run_variant<MutexQueue>(
      options, environment, "mutex_spsc", "spsc", "mutex", 1,
      false));
  results.push_back(run_variant<MpscAcquireRelease>(
      options, environment, "mpsc_acquire_release", "mpsc",
      "acquire_release", options.mpsc_producers, true));
  results.push_back(run_variant<MpscSequentiallyConsistent>(
      options, environment, "mpsc_seq_cst", "mpsc", "seq_cst",
      options.mpsc_producers, true));
  results.push_back(run_variant<MutexQueue>(
      options, environment, "mutex_mpsc", "mpsc", "mutex",
      options.mpsc_producers, false));
  return results;
}

}  // namespace matching_engine
