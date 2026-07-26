#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "matching_engine/benchmark.h"
#include "matching_engine/workload.h"

using namespace matching_engine;

TEST(EngineBenchmarkSmokeTest,
     ProcessesContinuousWarmupAndMeasuredStream) {
  constexpr std::size_t kWarmupMessages = 2'000;
  constexpr std::size_t kMeasuredMessages = 20'000;
  const WorkloadConfig workload_config{
      .seed = 42,
      .messages = kWarmupMessages + kMeasuredMessages,
  };
  const GeneratedWorkload workload = generate_workload(workload_config);
  ASSERT_EQ(workload.events.size(),
            kWarmupMessages + kMeasuredMessages);
  ASSERT_EQ(workload.events[kWarmupMessages - 1U].sequence,
            kWarmupMessages);
  ASSERT_EQ(workload.events[kWarmupMessages].sequence,
            kWarmupMessages + 1U);

  BenchmarkOptions options;
  options.seed = workload_config.seed;
  options.messages = kMeasuredMessages;
  options.warmup = kWarmupMessages;
  options.repetitions = 1;
  options.queue_capacity = 64;
  const std::span<const Event> warmup(workload.events.data(),
                                      kWarmupMessages);
  const std::span<const Event> measured(
      workload.events.data() + kWarmupMessages, kMeasuredMessages);

  const RunMetrics metrics = run_engine_once(options, warmup, measured);

  EXPECT_EQ(metrics.processed, kMeasuredMessages);
  EXPECT_EQ(metrics.rejected, 0U);
  EXPECT_EQ(metrics.accepted, metrics.consumed);
  EXPECT_EQ(metrics.push_attempts,
            metrics.accepted + metrics.full_responses);
  EXPECT_EQ(metrics.latency.sample_count, metrics.processed);
  EXPECT_GT(metrics.quotes, 0U);
  EXPECT_GT(metrics.orders, 0U);
  EXPECT_GT(metrics.trade_messages, 0U);
  EXPECT_GT(metrics.match_trades, 0U);
  EXPECT_EQ(metrics.processed,
            metrics.quotes + metrics.orders + metrics.trade_messages);
  EXPECT_TRUE(metrics.reconciled);
  EXPECT_TRUE(metrics.invariants_ok);
}

TEST(EngineBenchmarkSmokeTest,
     RequiresMatchTradesInAdditionToAllInputClasses) {
  const std::array<Event, 3> events{
      Event::quote(1, Side::Buy, 10'000, 10),
      Event::add(2, 1, Side::Buy, 10'000, 10),
      Event::execute(3, 1, 10),
  };
  BenchmarkOptions options;
  options.messages = events.size();
  options.warmup = 0;
  options.repetitions = 1;
  options.queue_capacity = 64;

  const RunMetrics metrics = run_engine_once(options, {}, events);

  EXPECT_EQ(metrics.processed, events.size());
  EXPECT_EQ(metrics.quotes, 1U);
  EXPECT_EQ(metrics.orders, 1U);
  EXPECT_EQ(metrics.trade_messages, 1U);
  EXPECT_EQ(metrics.match_trades, 0U);
  EXPECT_FALSE(metrics.reconciled);
  EXPECT_TRUE(metrics.invariants_ok);
}
