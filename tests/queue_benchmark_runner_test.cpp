#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "matching_engine/benchmark.h"
#include "matching_engine/queue_benchmark.h"

using matching_engine::BenchmarkOptions;
using matching_engine::QueuePayload;
using matching_engine::run_all_queue_variants;
using matching_engine::summarize_report;

static_assert(sizeof(QueuePayload) == 64U);

TEST(QueueBenchmarkRunnerTest, RunsSixComparableVariants) {
  BenchmarkOptions options;
  options.seed = 42;
  options.messages = 20'000;
  options.warmup = 2'000;
  options.repetitions = 1;
  options.queue_capacity = 64;
  options.mpsc_producers = 4;

  struct VariantExpectation {
    std::string_view name;
    std::string_view topology;
    std::string_view memory_order;
    std::uint32_t producer_count;
  };
  constexpr std::array<VariantExpectation, 6> expected{{
      {"spsc_acquire_release", "spsc", "acquire_release", 1},
      {"spsc_seq_cst", "spsc", "seq_cst", 1},
      {"mutex_spsc", "spsc", "mutex", 1},
      {"mpsc_acquire_release", "mpsc", "acquire_release", 4},
      {"mpsc_seq_cst", "mpsc", "seq_cst", 4},
      {"mutex_mpsc", "mpsc", "mutex", 4},
  }};

  const auto results = run_all_queue_variants(options);

  ASSERT_EQ(results.size(), expected.size());
  for (std::size_t index = 0; index < expected.size(); ++index) {
    SCOPED_TRACE(expected[index].name);
    const auto& result = results[index];
    const auto& report = result.report;

    EXPECT_EQ(result.name, expected[index].name);
    EXPECT_EQ(result.topology, expected[index].topology);
    EXPECT_EQ(result.memory_order, expected[index].memory_order);
    EXPECT_EQ(result.producer_count, expected[index].producer_count);
    EXPECT_EQ(result.child_seeds.size(), expected[index].producer_count);
    EXPECT_EQ(report.name, result.name);
    EXPECT_EQ(report.options.seed, options.seed);
    EXPECT_EQ(report.options.messages, options.messages);
    EXPECT_EQ(report.options.warmup, options.warmup);
    EXPECT_EQ(report.options.repetitions, options.repetitions);
    EXPECT_EQ(report.options.queue_capacity, options.queue_capacity);
    EXPECT_EQ(report.options.mpsc_producers, options.mpsc_producers);

    ASSERT_EQ(report.runs.size(), options.repetitions);
    const auto& run = report.runs.front();
    EXPECT_EQ(run.processed, options.messages);
    EXPECT_EQ(run.accepted + run.rejected, run.processed);
    EXPECT_EQ(run.accepted, run.consumed);
    EXPECT_EQ(run.push_attempts,
              run.accepted + run.full_responses);
    EXPECT_EQ(run.rejected, 0U);
    EXPECT_EQ(run.quotes, 0U);
    EXPECT_EQ(run.orders, 0U);
    EXPECT_EQ(run.trade_messages, 0U);
    EXPECT_EQ(run.match_trades, 0U);
    EXPECT_EQ(run.latency.sample_count, options.messages);
    EXPECT_TRUE(result.attempts_reconcile);
    EXPECT_TRUE(result.delivery_reconciles);
    EXPECT_TRUE(result.exact_once);
    EXPECT_TRUE(result.per_producer_order);
    EXPECT_TRUE(run.reconciled);
    EXPECT_TRUE(run.invariants_ok);
    EXPECT_TRUE(report.reconciled);
    EXPECT_TRUE(report.invariants_ok);

    const auto summary = summarize_report(report);
    EXPECT_TRUE(summary.valid) << summary.error;
  }

  EXPECT_EQ(results[0].child_seeds, results[1].child_seeds);
  EXPECT_EQ(results[0].child_seeds, results[2].child_seeds);
  EXPECT_EQ(results[3].child_seeds, results[4].child_seeds);
  EXPECT_EQ(results[3].child_seeds, results[5].child_seeds);
}
