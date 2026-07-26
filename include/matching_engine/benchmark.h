#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "matching_engine/event.h"

namespace matching_engine {

struct BenchmarkOptions {
  std::uint64_t seed{42};
  std::size_t messages{1'000'000};
  std::size_t warmup{100'000};
  std::uint32_t repetitions{3};
  std::size_t queue_capacity{1024};
  std::uint32_t mpsc_producers{4};
  std::filesystem::path report_prefix{"reports/native/run"};
  bool require_targets{false};
};

struct OptionsResult {
  bool ok{};
  BenchmarkOptions value;
  std::string error;
};

struct Environment {
  std::string os;
  std::string architecture;
  std::string cpu;
  std::string compiler;
  std::string build_type;
  std::string source_version;
};

struct LatencyBucket {
  std::uint64_t latency_ns{};
  std::uint64_t count{};
};

struct LatencyHistogram {
  std::uint64_t sample_count{};
  std::vector<LatencyBucket> buckets;
};

struct RunMetrics {
  std::uint64_t processed{};
  std::uint64_t accepted{};
  std::uint64_t rejected{};
  std::uint64_t quotes{};
  std::uint64_t orders{};
  std::uint64_t trade_messages{};
  std::uint64_t match_trades{};
  std::uint64_t push_attempts{};
  std::uint64_t full_responses{};
  std::uint64_t consumed{};
  std::uint64_t elapsed_ns{};
  LatencyHistogram latency;
  bool reconciled{};
  bool invariants_ok{};
};

struct BenchmarkReport {
  std::string name;
  std::string latency_definition;
  BenchmarkOptions options;
  Environment environment;
  std::vector<RunMetrics> runs;
  bool lock_free{};
  bool reconciled{};
  bool invariants_ok{};
};

struct BenchmarkSummary {
  bool valid{};
  std::string error;
  std::uint64_t processed{};
  std::uint64_t quotes{};
  std::uint64_t orders{};
  std::uint64_t trade_messages{};
  std::uint64_t match_trades{};
  std::uint64_t elapsed_ns{};
  long double messages_per_second{};
  std::uint64_t p50_latency_ns{};
  std::uint64_t p95_latency_ns{};
  std::uint64_t p99_latency_ns{};
  bool throughput_target_met{};
  bool latency_target_met{};
  bool reconciled{};
  bool invariants_ok{};
  bool lock_free{};
  bool combined_pass{};
};

OptionsResult parse_benchmark_options(int argc, char** argv);
Environment capture_environment();
RunMetrics run_engine_once(const BenchmarkOptions& options,
                           std::span<const Event> warmup,
                           std::span<const Event> measured);
LatencyHistogram compress_latency_samples(
    std::vector<std::uint64_t> samples);
std::uint64_t percentile_nearest_rank(
    std::vector<std::uint64_t> samples, double percentile);
// Canonicalizes unsorted/duplicate buckets and throws std::invalid_argument
// when bucket counts do not exactly represent sample_count.
std::uint64_t percentile_nearest_rank(
    const LatencyHistogram& histogram, double percentile);
BenchmarkSummary summarize_report(const BenchmarkReport& report);
bool write_json(const BenchmarkReport& report,
                const std::filesystem::path& report_prefix,
                std::string& error);
bool write_markdown(const BenchmarkReport& report,
                    const std::filesystem::path& report_prefix,
                    std::string& error);

}  // namespace matching_engine
