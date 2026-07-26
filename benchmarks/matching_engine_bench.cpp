#include <cstddef>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <utility>

#include "matching_engine/benchmark.h"
#include "matching_engine/memory_order.h"
#include "matching_engine/spsc_ring.h"
#include "matching_engine/workload.h"

namespace {

using namespace matching_engine;

const char* bool_text(bool value) { return value ? "true" : "false"; }

int run_benchmark(int argc, char** argv) {
  const OptionsResult parsed = parse_benchmark_options(argc, argv);
  if (!parsed.ok) {
    std::cerr << "error: " << parsed.error << '\n';
    return 2;
  }
  const BenchmarkOptions& options = parsed.value;
  if (options.warmup >
      std::numeric_limits<std::size_t>::max() - options.messages) {
    std::cerr << "error: --warmup plus --messages is too large\n";
    return 2;
  }

  const WorkloadConfig workload_config{
      .seed = options.seed,
      .messages = options.warmup + options.messages,
  };
  const GeneratedWorkload workload = generate_workload(workload_config);
  const std::span<const Event> warmup(workload.events.data(),
                                      options.warmup);
  const std::span<const Event> measured(
      workload.events.data() + options.warmup, options.messages);

  BenchmarkReport report;
  report.name = "matching_engine_spsc";
  report.latency_definition =
      "immediately before each successful SPSC enqueue attempt through "
      "immediately after ReplayEngine::process; failed-attempt timestamps "
      "are discarded; every measured message is sampled";
  report.options = options;
  report.environment = capture_environment();
  report.runs.reserve(options.repetitions);
  report.lock_free =
      SpscRing<Event, MemoryOrderMode::AcquireRelease>(
          options.queue_capacity)
          .lock_free();
  report.reconciled = true;
  report.invariants_ok = true;

  for (std::uint32_t repetition = 0; repetition < options.repetitions;
       ++repetition) {
    RunMetrics run = run_engine_once(options, warmup, measured);
    report.reconciled = report.reconciled && run.reconciled;
    report.invariants_ok = report.invariants_ok && run.invariants_ok;
    report.runs.push_back(std::move(run));
  }

  const BenchmarkSummary summary = summarize_report(report);
  if (!summary.valid) {
    std::cerr << "error: " << summary.error << '\n';
    return 3;
  }

  std::string error;
  if (!write_json(report, options.report_prefix, error)) {
    std::cerr << "error: " << error << '\n';
    return 2;
  }
  if (!write_markdown(report, options.report_prefix, error)) {
    std::cerr << "error: " << error << '\n';
    return 2;
  }

  std::cout << "processed=" << summary.processed
            << " quotes=" << summary.quotes
            << " orders=" << summary.orders
            << " trade_messages=" << summary.trade_messages
            << " match_trades=" << summary.match_trades
            << " elapsed_ns=" << summary.elapsed_ns
            << " messages_per_second=" << std::fixed
            << std::setprecision(3) << summary.messages_per_second
            << " p50_ns=" << summary.p50_latency_ns
            << " p95_ns=" << summary.p95_latency_ns
            << " p99_ns=" << summary.p99_latency_ns
            << " reconciled=" << bool_text(summary.reconciled)
            << " invariants_ok=" << bool_text(summary.invariants_ok)
            << " throughput_target_met="
            << bool_text(summary.throughput_target_met)
            << " latency_target_met="
            << bool_text(summary.latency_target_met) << '\n';

  if (!summary.reconciled || !summary.invariants_ok) {
    return 3;
  }
  if (options.require_targets &&
      (!summary.throughput_target_met || !summary.latency_target_met)) {
    return 4;
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    return run_benchmark(argc, argv);
  } catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << '\n';
    return 3;
  }
}
