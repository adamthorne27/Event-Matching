#include "matching_engine/benchmark.h"

#include <algorithm>
#include <barrier>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "matching_engine/memory_order.h"
#include "matching_engine/replay.h"
#include "matching_engine/spsc_ring.h"
#include "matching_engine/workload.h"

#if defined(__APPLE__) || defined(__linux__)
#include <sys/utsname.h>
#endif

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

#ifndef MATCHING_ENGINE_BUILD_TYPE
#define MATCHING_ENGINE_BUILD_TYPE "unknown"
#endif

#ifndef MATCHING_ENGINE_SOURCE_VERSION
#define MATCHING_ENGINE_SOURCE_VERSION "unversioned"
#endif

namespace matching_engine {
namespace {

constexpr std::uint64_t kThroughputTarget = 4'200'000;
constexpr std::uint64_t kThroughputRatioNumerator = 21;
constexpr std::uint64_t kThroughputRatioDenominator = 5'000;
constexpr std::uint64_t kLatencyTargetP99Ns = 35'000;

struct Envelope {
  Event event;
  std::uint64_t enqueued_ns{};
};

std::uint64_t steady_now_ns() noexcept {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

template <typename Integer>
bool parse_integer(std::string_view text, Integer& value) {
  if (text.empty()) {
    return false;
  }
  const char* const end = text.data() + text.size();
  const std::from_chars_result result =
      std::from_chars(text.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end;
}

bool option_value(int argc, char** argv, int& index,
                  std::string_view option, std::string_view& value,
                  std::string& error) {
  if (index + 1 >= argc ||
      std::string_view(argv[index + 1]).starts_with("--")) {
    error = "missing value for " + std::string(option);
    return false;
  }
  ++index;
  value = argv[index];
  return true;
}

template <typename Integer>
bool numeric_option(int argc, char** argv, int& index,
                    std::string_view option, Integer& value,
                    std::string& error) {
  std::string_view text;
  if (!option_value(argc, argv, index, option, text, error)) {
    return false;
  }
  if (!parse_integer(text, value)) {
    error = "invalid value for " + std::string(option);
    return false;
  }
  return true;
}

OptionsResult invalid_options(BenchmarkOptions options, std::string error) {
  return OptionsResult{false, std::move(options), std::move(error)};
}

std::uint64_t nearest_rank(std::uint64_t sample_count,
                           double percentile) {
  if (sample_count == 0 || !std::isfinite(percentile)) {
    return 0;
  }
  if (percentile <= 0.0) {
    return 1;
  }
  if (percentile >= 1.0) {
    return sample_count;
  }
  const long double scaled =
      static_cast<long double>(percentile) *
      static_cast<long double>(sample_count);
  const auto rank = static_cast<std::uint64_t>(std::ceil(scaled));
  return rank == 0 ? 1 : rank;
}

std::string trim(std::string value) {
  const auto trimmable = [](char character) {
    return character == ' ' || character == '\t' || character == '\r' ||
           character == '\n' || character == '\0';
  };
  std::size_t first = 0;
  while (first < value.size() && trimmable(value[first])) {
    ++first;
  }
  std::size_t last = value.size();
  while (last > first && trimmable(value[last - 1U])) {
    --last;
  }
  return value.substr(first, last - first);
}

std::string cpu_description() {
#if defined(__APPLE__)
  std::size_t size = 0;
  if (sysctlbyname("machdep.cpu.brand_string", nullptr, &size, nullptr, 0) ==
          0 &&
      size > 0) {
    std::string value(size, '\0');
    if (sysctlbyname("machdep.cpu.brand_string", value.data(), &size, nullptr,
                     0) == 0) {
      value.resize(size);
      const std::string result = trim(std::move(value));
      if (!result.empty()) {
        return result;
      }
    }
  }

  size = 0;
  if (sysctlbyname("hw.model", nullptr, &size, nullptr, 0) == 0 && size > 0) {
    std::string value(size, '\0');
    if (sysctlbyname("hw.model", value.data(), &size, nullptr, 0) == 0) {
      value.resize(size);
      const std::string result = trim(std::move(value));
      if (!result.empty()) {
        return result;
      }
    }
  }
#elif defined(__linux__)
  std::ifstream input("/proc/cpuinfo");
  std::string line;
  while (std::getline(input, line)) {
    const std::size_t colon = line.find(':');
    if (colon == std::string::npos) {
      continue;
    }
    const std::string key = trim(line.substr(0, colon));
    if (key == "model name" || key == "Hardware" || key == "Processor") {
      const std::string value = trim(line.substr(colon + 1U));
      if (!value.empty()) {
        return value;
      }
    }
  }
#endif
  return "unknown";
}

std::string compiler_description() {
#if defined(__apple_build_version__)
  return std::string("Apple Clang ") + __clang_version__;
#elif defined(__clang__)
  return std::string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
  return std::string("GCC ") + __VERSION__;
#elif defined(_MSC_VER)
  return "MSVC " + std::to_string(_MSC_VER);
#else
  return "unknown";
#endif
}

bool checked_add(std::uint64_t left, std::uint64_t right,
                 std::uint64_t& result) {
  if (right > std::numeric_limits<std::uint64_t>::max() - left) {
    return false;
  }
  result = left + right;
  return true;
}

bool canonicalize_histogram(const LatencyHistogram& histogram,
                            LatencyHistogram& result,
                            std::string& error) {
  if (histogram.sample_count == 0 && !histogram.buckets.empty()) {
    error = "latency histogram has buckets but sample_count is zero";
    return false;
  }
  if (histogram.sample_count != 0 && histogram.buckets.empty()) {
    error = "latency histogram is empty but sample_count is nonzero";
    return false;
  }

  std::vector<LatencyBucket> sorted = histogram.buckets;
  std::sort(sorted.begin(), sorted.end(),
            [](const LatencyBucket& left, const LatencyBucket& right) {
              return left.latency_ns < right.latency_ns;
            });

  std::vector<LatencyBucket> merged;
  merged.reserve(sorted.size());
  std::uint64_t count_sum = 0;
  for (const LatencyBucket& bucket : sorted) {
    if (bucket.count == 0) {
      error = "latency histogram contains a zero-count bucket";
      return false;
    }
    if (!merged.empty() &&
        merged.back().latency_ns == bucket.latency_ns) {
      std::uint64_t merged_count = 0;
      if (!checked_add(merged.back().count, bucket.count, merged_count)) {
        error = "latency histogram duplicate bucket count overflow at "
                "latency_ns=" +
                std::to_string(bucket.latency_ns);
        return false;
      }
      merged.back().count = merged_count;
    } else {
      merged.push_back(bucket);
    }
    if (!checked_add(count_sum, bucket.count, count_sum)) {
      error = "latency histogram bucket counts overflow";
      return false;
    }
  }
  if (count_sum != histogram.sample_count) {
    error = "latency histogram sample_count does not match bucket counts";
    return false;
  }

  result.sample_count = histogram.sample_count;
  result.buckets = std::move(merged);
  return true;
}

bool add_aggregate_counter(std::uint64_t& aggregate, std::uint64_t value,
                           std::string_view name, std::string& error) {
  std::uint64_t sum = 0;
  if (!checked_add(aggregate, value, sum)) {
    error = "aggregate " + std::string(name) + " overflow";
    return false;
  }
  aggregate = sum;
  return true;
}

bool aggregate_runs(const std::vector<RunMetrics>& runs,
                    RunMetrics& aggregate, std::string& error) {
  aggregate = {};
  for (const RunMetrics& run : runs) {
    if (!add_aggregate_counter(aggregate.processed, run.processed,
                               "processed", error) ||
        !add_aggregate_counter(aggregate.accepted, run.accepted,
                               "accepted", error) ||
        !add_aggregate_counter(aggregate.rejected, run.rejected,
                               "rejected", error) ||
        !add_aggregate_counter(aggregate.quotes, run.quotes,
                               "quotes", error) ||
        !add_aggregate_counter(aggregate.orders, run.orders,
                               "orders", error) ||
        !add_aggregate_counter(aggregate.trade_messages,
                               run.trade_messages, "trade_messages",
                               error) ||
        !add_aggregate_counter(aggregate.match_trades,
                               run.match_trades, "match_trades", error) ||
        !add_aggregate_counter(aggregate.push_attempts, run.push_attempts,
                               "push_attempts", error) ||
        !add_aggregate_counter(aggregate.full_responses,
                               run.full_responses, "full_responses", error) ||
        !add_aggregate_counter(aggregate.consumed, run.consumed,
                               "consumed", error) ||
        !add_aggregate_counter(aggregate.elapsed_ns, run.elapsed_ns,
                               "elapsed_ns", error) ||
        !add_aggregate_counter(aggregate.latency.sample_count,
                               run.latency.sample_count,
                               "latency sample_count", error)) {
      return false;
    }
    aggregate.latency.buckets.insert(aggregate.latency.buckets.end(),
                                     run.latency.buckets.begin(),
                                     run.latency.buckets.end());
  }
  return true;
}

bool validate_timing(const RunMetrics& metrics, std::string_view label,
                     std::string& error) {
  if (metrics.elapsed_ns != 0) {
    return true;
  }
  if (metrics.processed != 0) {
    error = std::string(label) +
            " has processed messages but elapsed_ns is zero";
    return false;
  }
  if (metrics.accepted != 0 || metrics.rejected != 0 ||
      metrics.quotes != 0 || metrics.orders != 0 ||
      metrics.trade_messages != 0 || metrics.match_trades != 0 ||
      metrics.push_attempts != 0 || metrics.full_responses != 0 ||
      metrics.consumed != 0 ||
      metrics.latency.sample_count != 0 || !metrics.latency.buckets.empty()) {
    error = std::string(label) +
            " has zero processed and elapsed_ns but nonzero raw evidence";
    return false;
  }
  return true;
}

bool run_reconciles(const RunMetrics& run) {
  std::uint64_t processed_from_outcomes = 0;
  if (!checked_add(run.accepted, run.rejected,
                   processed_from_outcomes) ||
      processed_from_outcomes != run.processed ||
      run.consumed != run.processed) {
    return false;
  }

  std::uint64_t attempts_from_queue = 0;
  if (!checked_add(run.consumed, run.full_responses,
                   attempts_from_queue) ||
      attempts_from_queue != run.push_attempts ||
      run.latency.sample_count != run.processed) {
    return false;
  }

  const bool has_engine_classes =
      run.quotes != 0 || run.orders != 0 || run.trade_messages != 0;
  if (!has_engine_classes) {
    return true;
  }

  std::uint64_t quote_and_order_messages = 0;
  std::uint64_t classified_messages = 0;
  return checked_add(run.quotes, run.orders, quote_and_order_messages) &&
         checked_add(quote_and_order_messages, run.trade_messages,
                     classified_messages) &&
         classified_messages == run.processed;
}

std::uint64_t minimum_processed_for_throughput_target(
    std::uint64_t elapsed_ns) {
  const std::uint64_t quotient =
      elapsed_ns / kThroughputRatioDenominator;
  const std::uint64_t remainder =
      elapsed_ns % kThroughputRatioDenominator;
  const std::uint64_t remainder_required =
      (remainder * kThroughputRatioNumerator +
       kThroughputRatioDenominator - 1U) /
      kThroughputRatioDenominator;
  return quotient * kThroughputRatioNumerator + remainder_required;
}

struct DerivedMetrics {
  long double messages_per_second{};
  std::uint64_t p50_latency_ns{};
  std::uint64_t p95_latency_ns{};
  std::uint64_t p99_latency_ns{};
};

std::uint64_t percentile_from_canonical_histogram(
    const LatencyHistogram& histogram, double percentile) {
  const std::uint64_t rank = nearest_rank(histogram.sample_count, percentile);
  if (rank == 0) {
    return 0;
  }

  std::uint64_t cumulative = 0;
  for (const LatencyBucket& bucket : histogram.buckets) {
    if (bucket.count >= rank - cumulative) {
      return bucket.latency_ns;
    }
    cumulative += bucket.count;
  }
  throw std::invalid_argument(
      "latency histogram exhausted before nearest rank");
}

DerivedMetrics derive_metrics(const RunMetrics& metrics) {
  DerivedMetrics derived;
  if (metrics.elapsed_ns != 0) {
    derived.messages_per_second =
        static_cast<long double>(metrics.processed) * 1'000'000'000.0L /
        static_cast<long double>(metrics.elapsed_ns);
  }
  derived.p50_latency_ns =
      percentile_from_canonical_histogram(metrics.latency, 0.50);
  derived.p95_latency_ns =
      percentile_from_canonical_histogram(metrics.latency, 0.95);
  derived.p99_latency_ns =
      percentile_from_canonical_histogram(metrics.latency, 0.99);
  return derived;
}

struct CalculatedReport {
  std::vector<RunMetrics> runs;
  std::vector<DerivedMetrics> run_derived;
  RunMetrics aggregate;
  DerivedMetrics aggregate_derived;
  bool reconciled{};
  bool invariants_ok{};
  bool throughput_target_met{};
  bool latency_target_met{};
  bool combined_pass{};
};

bool calculate_report(const BenchmarkReport& report,
                      CalculatedReport& calculated, std::string& error) {
  calculated = {};
  calculated.runs = report.runs;
  calculated.run_derived.reserve(calculated.runs.size());
  for (std::size_t index = 0; index < calculated.runs.size(); ++index) {
    RunMetrics& run = calculated.runs[index];
    LatencyHistogram canonical;
    std::string histogram_error;
    if (!canonicalize_histogram(run.latency, canonical, histogram_error)) {
      error = "run " + std::to_string(index + 1U) + " " + histogram_error;
      return false;
    }
    run.latency = std::move(canonical);
    const std::string label = "run " + std::to_string(index + 1U);
    if (!validate_timing(run, label, error)) {
      return false;
    }
    calculated.run_derived.push_back(derive_metrics(run));
  }
  if (!aggregate_runs(calculated.runs, calculated.aggregate, error)) {
    return false;
  }
  calculated.reconciled = true;
  calculated.invariants_ok = true;
  for (const RunMetrics& run : calculated.runs) {
    calculated.reconciled =
        calculated.reconciled && run.reconciled && run_reconciles(run);
    calculated.invariants_ok =
        calculated.invariants_ok && run.invariants_ok;
  }
  if (report.reconciled != calculated.reconciled) {
    error = "report reconciled status disagrees with derived run status";
    return false;
  }
  if (report.invariants_ok != calculated.invariants_ok) {
    error = "report invariants_ok status disagrees with derived run status";
    return false;
  }
  LatencyHistogram aggregate_histogram;
  std::string histogram_error;
  if (!canonicalize_histogram(calculated.aggregate.latency,
                              aggregate_histogram, histogram_error)) {
    error = "aggregate " + histogram_error;
    return false;
  }
  calculated.aggregate.latency = std::move(aggregate_histogram);
  if (!validate_timing(calculated.aggregate, "aggregate", error)) {
    return false;
  }
  calculated.aggregate_derived = derive_metrics(calculated.aggregate);
  calculated.throughput_target_met =
      calculated.aggregate.elapsed_ns != 0 &&
      calculated.aggregate.processed >=
          minimum_processed_for_throughput_target(
              calculated.aggregate.elapsed_ns);
  calculated.latency_target_met =
      calculated.aggregate.latency.sample_count != 0 &&
      calculated.aggregate_derived.p99_latency_ns < kLatencyTargetP99Ns;
  calculated.combined_pass =
      report.lock_free && calculated.reconciled &&
      calculated.invariants_ok &&
      calculated.throughput_target_met && calculated.latency_target_met;
  return true;
}

void write_json_string(std::ostream& output, std::string_view value) {
  constexpr char kHex[] = "0123456789abcdef";
  output << '"';
  for (const char byte : value) {
    const auto character = static_cast<unsigned char>(byte);
    switch (character) {
      case '"':
        output << "\\\"";
        break;
      case '\\':
        output << "\\\\";
        break;
      case '\b':
        output << "\\b";
        break;
      case '\f':
        output << "\\f";
        break;
      case '\n':
        output << "\\n";
        break;
      case '\r':
        output << "\\r";
        break;
      case '\t':
        output << "\\t";
        break;
      default:
        if (character < 0x20U) {
          output << "\\u00" << kHex[character >> 4U]
                 << kHex[character & 0x0fU];
        } else {
          output << static_cast<char>(character);
        }
    }
  }
  output << '"';
}

void write_json_histogram(std::ostream& output,
                          const LatencyHistogram& histogram) {
  output << '[';
  for (std::size_t index = 0; index < histogram.buckets.size(); ++index) {
    if (index != 0) {
      output << ", ";
    }
    const LatencyBucket& bucket = histogram.buckets[index];
    output << '[' << bucket.latency_ns << ", " << bucket.count << ']';
  }
  output << ']';
}

const char* bool_text(bool value);

void write_json_metrics(std::ostream& output, const RunMetrics& metrics,
                        const DerivedMetrics& derived,
                        std::string_view indent,
                        bool include_run_status) {
  output << indent << "\"processed\": " << metrics.processed << ",\n"
         << indent << "\"accepted\": " << metrics.accepted << ",\n"
         << indent << "\"rejected\": " << metrics.rejected << ",\n"
         << indent << "\"quotes\": " << metrics.quotes << ",\n"
         << indent << "\"orders\": " << metrics.orders << ",\n"
         << indent << "\"trade_messages\": "
         << metrics.trade_messages << ",\n"
         << indent << "\"match_trades\": " << metrics.match_trades
         << ",\n"
         << indent << "\"push_attempts\": " << metrics.push_attempts
         << ",\n"
         << indent << "\"full_responses\": " << metrics.full_responses
         << ",\n"
         << indent << "\"consumed\": " << metrics.consumed << ",\n"
         << indent << "\"elapsed_ns\": " << metrics.elapsed_ns << ",\n"
         << indent << "\"messages_per_second\": " << std::fixed
         << std::setprecision(3) << derived.messages_per_second << ",\n"
         << indent << "\"latency_sample_count\": "
         << metrics.latency.sample_count << ",\n"
         << indent << "\"latency_histogram_ns\": ";
  write_json_histogram(output, metrics.latency);
  output << ",\n"
         << indent << "\"p50_latency_ns\": " << derived.p50_latency_ns
         << ",\n"
         << indent << "\"p95_latency_ns\": " << derived.p95_latency_ns
         << ",\n"
         << indent << "\"p99_latency_ns\": " << derived.p99_latency_ns;
  if (include_run_status) {
    output << ",\n"
           << indent << "\"reconciled\": "
           << bool_text(metrics.reconciled) << ",\n"
           << indent << "\"invariants_ok\": "
           << bool_text(metrics.invariants_ok);
  }
  output << '\n';
}

std::string markdown_inline(std::string_view value) {
  std::string result;
  result.reserve(value.size());
  for (const char character : value) {
    if (character == '\n' || character == '\r' || character == '\t') {
      result.push_back(' ');
    } else if (character == '|') {
      result += "\\|";
    } else {
      result.push_back(character);
    }
  }
  return result;
}

std::string markdown_code_span(std::string_view value) {
  std::string content;
  content.reserve(value.size());
  std::size_t longest_backtick_run = 0;
  std::size_t current_backtick_run = 0;
  for (const char character : value) {
    if (character == '\n' || character == '\r' || character == '\t') {
      content.push_back(' ');
      current_backtick_run = 0;
    } else {
      content.push_back(character);
      if (character == '`') {
        ++current_backtick_run;
        longest_backtick_run =
            std::max(longest_backtick_run, current_backtick_run);
      } else {
        current_backtick_run = 0;
      }
    }
  }

  const std::string fence(longest_backtick_run + 1U, '`');
  const bool pad = longest_backtick_run != 0 ||
                   (!content.empty() &&
                    (content.front() == ' ' || content.back() == ' '));
  return fence + (pad ? " " : "") + content + (pad ? " " : "") + fence;
}

const char* bool_text(bool value) { return value ? "true" : "false"; }

bool write_atomically(const std::filesystem::path& report_prefix,
                      std::string_view extension,
                      const std::string& contents, std::string& error) {
  error.clear();
  std::filesystem::path final_path = report_prefix;
  final_path += extension;
  std::filesystem::path temporary_path = final_path;
  temporary_path += ".tmp";

  const std::filesystem::path parent = final_path.parent_path();
  if (!parent.empty()) {
    std::error_code directory_error;
    std::filesystem::create_directories(parent, directory_error);
    if (directory_error) {
      error = "could not create report directory: " +
              directory_error.message();
      return false;
    }
  }

  std::ofstream output(temporary_path,
                       std::ios::binary | std::ios::out | std::ios::trunc);
  output.imbue(std::locale::classic());
  if (!output) {
    error = "could not open temporary report: " + temporary_path.string();
    return false;
  }
  output << contents;
  output.close();
  if (!output) {
    std::error_code remove_error;
    std::filesystem::remove(temporary_path, remove_error);
    error = "could not write temporary report: " + temporary_path.string();
    return false;
  }

  std::error_code rename_error;
  std::filesystem::rename(temporary_path, final_path, rename_error);
  if (rename_error) {
    std::error_code remove_error;
    std::filesystem::remove(temporary_path, remove_error);
    error = "could not rename temporary report: " + rename_error.message();
    return false;
  }
  return true;
}

bool reject_invalid_report(const std::filesystem::path& report_prefix,
                           std::string_view extension,
                           std::string validation_error,
                           std::string& error) {
  std::filesystem::path temporary_path = report_prefix;
  temporary_path += extension;
  temporary_path += ".tmp";
  std::error_code remove_error;
  std::filesystem::remove(temporary_path, remove_error);
  error = std::move(validation_error);
  if (remove_error) {
    error += "; could not remove temporary report: " +
             remove_error.message();
  }
  return false;
}

}  // namespace

OptionsResult parse_benchmark_options(int argc, char** argv) {
  BenchmarkOptions options;
  std::string error;

  for (int index = 1; index < argc; ++index) {
    const std::string_view option(argv[index]);
    if (option == "--require-targets") {
      options.require_targets = true;
    } else if (option == "--seed") {
      if (!numeric_option(argc, argv, index, option, options.seed, error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--messages") {
      if (!numeric_option(argc, argv, index, option, options.messages,
                          error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--warmup") {
      if (!numeric_option(argc, argv, index, option, options.warmup, error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--repetitions") {
      if (!numeric_option(argc, argv, index, option, options.repetitions,
                          error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--queue-capacity") {
      if (!numeric_option(argc, argv, index, option, options.queue_capacity,
                          error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--mpsc-producers") {
      if (!numeric_option(argc, argv, index, option, options.mpsc_producers,
                          error)) {
        return invalid_options(std::move(options), std::move(error));
      }
    } else if (option == "--report-prefix") {
      std::string_view value;
      if (!option_value(argc, argv, index, option, value, error)) {
        return invalid_options(std::move(options), std::move(error));
      }
      options.report_prefix = value;
    } else {
      return invalid_options(std::move(options),
                             "unknown option: " + std::string(option));
    }
  }

  if (options.messages == 0) {
    return invalid_options(std::move(options),
                           "--messages must be greater than zero");
  }
  if (options.repetitions == 0) {
    return invalid_options(std::move(options),
                           "--repetitions must be greater than zero");
  }
  if (options.queue_capacity < 2) {
    return invalid_options(std::move(options),
                           "--queue-capacity must be at least 2");
  }
  if (!std::has_single_bit(options.queue_capacity)) {
    return invalid_options(std::move(options),
                           "--queue-capacity must be a power of two");
  }
  if (options.mpsc_producers == 0) {
    return invalid_options(std::move(options),
                           "--mpsc-producers must be greater than zero");
  }
  return OptionsResult{true, std::move(options), {}};
}

Environment capture_environment() {
  Environment environment;
#if defined(__APPLE__) || defined(__linux__)
  utsname system{};
  if (uname(&system) == 0) {
    environment.os = std::string(system.sysname) + " " + system.release;
    environment.architecture = system.machine;
  }
#endif
  if (environment.os.empty()) {
    environment.os = "unknown";
  }
  if (environment.architecture.empty()) {
    environment.architecture = "unknown";
  }
  environment.cpu = cpu_description();
  environment.compiler = compiler_description();
  environment.build_type = MATCHING_ENGINE_BUILD_TYPE;
  environment.source_version = MATCHING_ENGINE_SOURCE_VERSION;
  return environment;
}

RunMetrics run_engine_once(const BenchmarkOptions& options,
                           std::span<const Event> warmup,
                           std::span<const Event> measured) {
  const WorkloadConfig workload_defaults;
  const Sequence initial_sequence =
      !warmup.empty() ? warmup.front().sequence
                      : (!measured.empty() ? measured.front().sequence : 1U);
  ReplayEngine engine{{workload_defaults.book, initial_sequence,
                       options.seed}};
  SpscRing<Envelope, MemoryOrderMode::AcquireRelease> queue(
      options.queue_capacity);
  std::vector<std::uint64_t> latency_samples(measured.size());

  std::uint64_t start_ns = 0;
  std::uint64_t end_ns = 0;
  std::uint64_t producer_push_attempts = 0;
  std::uint64_t producer_full_responses = 0;
  std::uint64_t producer_accepted = 0;
  std::uint64_t consumer_consumed = 0;
  ReplayCounters measured_counters;
  bool warmup_ok = true;
  bool measured_order_ok = true;
  bool latency_order_ok = true;

  auto record_start = [&start_ns]() noexcept { start_ns = steady_now_ns(); };
  std::barrier start_barrier(2, record_start);

  std::thread producer([&] {
    for (const Event& event : warmup) {
      const Envelope envelope{event, 0};
      while (!queue.try_push(envelope)) {
      }
    }

    start_barrier.arrive_and_wait();
    for (const Event& event : measured) {
      Envelope envelope{event, 0};
      for (;;) {
        ++producer_push_attempts;
        envelope.enqueued_ns = steady_now_ns();
        if (queue.try_push(envelope)) {
          ++producer_accepted;
          break;
        }
        ++producer_full_responses;
      }
    }
  });

  std::thread consumer([&] {
    Envelope envelope;
    std::size_t warmup_index = 0;
    while (warmup_index < warmup.size()) {
      if (!queue.try_pop(envelope)) {
        continue;
      }
      const ProcessOutcome outcome = engine.process(envelope.event);
      warmup_ok = warmup_ok && envelope.event == warmup[warmup_index] &&
                  outcome.apply.code == ApplyCode::Applied &&
                  outcome.expected_before == envelope.event.sequence;
      ++warmup_index;
    }
    const ReplayCounters warmup_counters = engine.counters();
    warmup_ok = warmup_ok &&
                warmup_counters.processed == warmup.size() &&
                warmup_counters.accepted == warmup.size() &&
                warmup_counters.rejected == 0;

    start_barrier.arrive_and_wait();
    while (consumer_consumed < measured.size()) {
      if (!queue.try_pop(envelope)) {
        continue;
      }
      const ProcessOutcome outcome = engine.process(envelope.event);
      const std::uint64_t applied_ns = steady_now_ns();
      const std::size_t measured_index =
          static_cast<std::size_t>(consumer_consumed);
      measured_order_ok =
          measured_order_ok && envelope.event == measured[measured_index] &&
          outcome.expected_before == envelope.event.sequence;
      if (applied_ns < envelope.enqueued_ns) {
        latency_order_ok = false;
        latency_samples[measured_index] = 0;
      } else {
        latency_samples[measured_index] =
            applied_ns - envelope.enqueued_ns;
      }
      ++consumer_consumed;
      if (consumer_consumed == measured.size()) {
        end_ns = applied_ns;
      }
    }

    const ReplayCounters final_counters = engine.counters();
    measured_counters.processed =
        final_counters.processed - warmup_counters.processed;
    measured_counters.accepted =
        final_counters.accepted - warmup_counters.accepted;
    measured_counters.rejected =
        final_counters.rejected - warmup_counters.rejected;
    measured_counters.quotes =
        final_counters.quotes - warmup_counters.quotes;
    measured_counters.orders =
        final_counters.orders - warmup_counters.orders;
    measured_counters.trades =
        final_counters.trades - warmup_counters.trades;
    measured_counters.controls =
        final_counters.controls - warmup_counters.controls;
    measured_counters.executions =
        final_counters.executions - warmup_counters.executions;
  });

  producer.join();
  consumer.join();

  RunMetrics metrics;
  metrics.processed = measured_counters.processed;
  metrics.accepted = measured_counters.accepted;
  metrics.rejected = measured_counters.rejected;
  metrics.quotes = measured_counters.quotes;
  metrics.orders = measured_counters.orders;
  metrics.trade_messages = measured_counters.trades;
  metrics.match_trades = measured_counters.executions;
  metrics.push_attempts = producer_push_attempts;
  metrics.full_responses = producer_full_responses;
  metrics.consumed = consumer_consumed;
  metrics.elapsed_ns = end_ns >= start_ns ? end_ns - start_ns : 0;
  metrics.latency = compress_latency_samples(std::move(latency_samples));
  metrics.reconciled =
      warmup_ok && measured_order_ok && latency_order_ok &&
      measured_counters.rejected == 0 &&
      measured_counters.processed == measured.size() &&
      measured_counters.accepted + measured_counters.rejected ==
          measured_counters.processed &&
      measured_counters.quotes != 0 && measured_counters.orders != 0 &&
      measured_counters.trades != 0 && measured_counters.executions != 0 &&
      measured_counters.controls == 0 &&
      measured_counters.processed ==
          measured_counters.quotes + measured_counters.orders +
              measured_counters.trades &&
      producer_accepted == measured.size() &&
      producer_accepted == consumer_consumed &&
      producer_push_attempts ==
          producer_accepted + producer_full_responses &&
      metrics.latency.sample_count == measured_counters.processed &&
      end_ns >= start_ns && (measured.empty() || metrics.elapsed_ns != 0);
  metrics.invariants_ok = engine.book().check_invariants().ok;
  return metrics;
}

LatencyHistogram compress_latency_samples(
    std::vector<std::uint64_t> samples) {
  std::sort(samples.begin(), samples.end());
  LatencyHistogram histogram;
  histogram.sample_count = static_cast<std::uint64_t>(samples.size());
  for (const std::uint64_t sample : samples) {
    if (!histogram.buckets.empty() &&
        histogram.buckets.back().latency_ns == sample) {
      ++histogram.buckets.back().count;
    } else {
      histogram.buckets.push_back(LatencyBucket{sample, 1});
    }
  }
  return histogram;
}

std::uint64_t percentile_nearest_rank(
    std::vector<std::uint64_t> samples, double percentile) {
  if (samples.empty()) {
    return 0;
  }
  std::sort(samples.begin(), samples.end());
  const std::uint64_t rank =
      nearest_rank(static_cast<std::uint64_t>(samples.size()), percentile);
  if (rank == 0) {
    return 0;
  }
  return samples[static_cast<std::size_t>(rank - 1U)];
}

std::uint64_t percentile_nearest_rank(
    const LatencyHistogram& histogram, double percentile) {
  LatencyHistogram canonical;
  std::string error;
  if (!canonicalize_histogram(histogram, canonical, error)) {
    throw std::invalid_argument(error);
  }
  return percentile_from_canonical_histogram(canonical, percentile);
}

BenchmarkSummary summarize_report(const BenchmarkReport& report) {
  BenchmarkSummary summary;
  CalculatedReport calculated;
  if (!calculate_report(report, calculated, summary.error)) {
    return summary;
  }

  summary.valid = true;
  summary.processed = calculated.aggregate.processed;
  summary.quotes = calculated.aggregate.quotes;
  summary.orders = calculated.aggregate.orders;
  summary.trade_messages = calculated.aggregate.trade_messages;
  summary.match_trades = calculated.aggregate.match_trades;
  summary.elapsed_ns = calculated.aggregate.elapsed_ns;
  summary.messages_per_second =
      calculated.aggregate_derived.messages_per_second;
  summary.p50_latency_ns =
      calculated.aggregate_derived.p50_latency_ns;
  summary.p95_latency_ns =
      calculated.aggregate_derived.p95_latency_ns;
  summary.p99_latency_ns =
      calculated.aggregate_derived.p99_latency_ns;
  summary.throughput_target_met = calculated.throughput_target_met;
  summary.latency_target_met = calculated.latency_target_met;
  summary.reconciled = calculated.reconciled;
  summary.invariants_ok = calculated.invariants_ok;
  summary.lock_free = report.lock_free;
  summary.combined_pass = calculated.combined_pass;
  return summary;
}

bool write_json(const BenchmarkReport& report,
                const std::filesystem::path& report_prefix,
                std::string& error) {
  const BenchmarkSummary summary = summarize_report(report);
  if (!summary.valid) {
    return reject_invalid_report(report_prefix, ".json",
                                 summary.error, error);
  }
  CalculatedReport calculated;
  std::string validation_error;
  if (!calculate_report(report, calculated, validation_error)) {
    return reject_invalid_report(report_prefix, ".json",
                                 std::move(validation_error), error);
  }
  const DerivedMetrics aggregate_derived{
      summary.messages_per_second, summary.p50_latency_ns,
      summary.p95_latency_ns, summary.p99_latency_ns};
  std::ostringstream output;
  output.imbue(std::locale::classic());
  output << "{\n  \"format_version\": 1,\n  \"name\": ";
  write_json_string(output, report.name);
  output << ",\n  \"latency_definition\": ";
  write_json_string(output, report.latency_definition);
  output << ",\n  \"options\": {\n"
         << "    \"seed\": " << report.options.seed << ",\n"
         << "    \"messages\": " << report.options.messages << ",\n"
         << "    \"warmup\": " << report.options.warmup << ",\n"
         << "    \"repetitions\": " << report.options.repetitions << ",\n"
         << "    \"queue_capacity\": " << report.options.queue_capacity
         << ",\n"
         << "    \"mpsc_producers\": " << report.options.mpsc_producers
         << ",\n"
         << "    \"report_prefix\": ";
  write_json_string(output, report.options.report_prefix.generic_string());
  output << ",\n    \"require_targets\": "
         << bool_text(report.options.require_targets)
         << "\n  },\n  \"environment\": {\n    \"os\": ";
  write_json_string(output, report.environment.os);
  output << ",\n    \"architecture\": ";
  write_json_string(output, report.environment.architecture);
  output << ",\n    \"cpu\": ";
  write_json_string(output, report.environment.cpu);
  output << ",\n    \"compiler\": ";
  write_json_string(output, report.environment.compiler);
  output << ",\n    \"build_type\": ";
  write_json_string(output, report.environment.build_type);
  output << ",\n    \"source_version\": ";
  write_json_string(output, report.environment.source_version);
  output << "\n  },\n  \"runs\": [";

  for (std::size_t index = 0; index < calculated.runs.size(); ++index) {
    output << (index == 0 ? "\n" : ",\n") << "    {\n"
           << "      \"run\": " << index + 1U << ",\n";
    write_json_metrics(output, calculated.runs[index],
                       calculated.run_derived[index], "      ", true);
    output << "    }";
  }
  if (!calculated.runs.empty()) {
    output << '\n';
  }
  output << "  ],\n  \"aggregate\": {\n";
  write_json_metrics(output, calculated.aggregate,
                     aggregate_derived, "    ", false);
  output << "  },\n  \"targets\": {\n"
         << "    \"throughput_messages_per_second_minimum\": "
         << kThroughputTarget << ",\n"
         << "    \"p99_latency_ns_exclusive_maximum\": "
         << kLatencyTargetP99Ns << "\n  },\n  \"status\": {\n"
         << "    \"lock_free\": " << bool_text(summary.lock_free) << ",\n"
         << "    \"reconciled\": " << bool_text(summary.reconciled)
         << ",\n"
         << "    \"invariants_ok\": " << bool_text(summary.invariants_ok)
         << ",\n"
         << "    \"throughput_target_met\": "
         << bool_text(summary.throughput_target_met) << ",\n"
         << "    \"latency_target_met\": "
         << bool_text(summary.latency_target_met) << ",\n"
         << "    \"combined_pass\": "
         << bool_text(summary.combined_pass) << "\n  }\n}\n";

  if (!output) {
    error = "could not render JSON report";
    return false;
  }
  return write_atomically(report_prefix, ".json", output.str(), error);
}

bool write_markdown(const BenchmarkReport& report,
                    const std::filesystem::path& report_prefix,
                    std::string& error) {
  const BenchmarkSummary summary = summarize_report(report);
  if (!summary.valid) {
    return reject_invalid_report(report_prefix, ".md",
                                 summary.error, error);
  }
  CalculatedReport calculated;
  std::string validation_error;
  if (!calculate_report(report, calculated, validation_error)) {
    return reject_invalid_report(report_prefix, ".md",
                                 std::move(validation_error), error);
  }
  const DerivedMetrics aggregate_derived{
      summary.messages_per_second, summary.p50_latency_ns,
      summary.p95_latency_ns, summary.p99_latency_ns};
  std::ostringstream output;
  output.imbue(std::locale::classic());
  output << "# Benchmark Report: " << markdown_inline(report.name) << "\n\n"
         << "Format version: 1\n\n"
         << "Latency definition: "
         << markdown_code_span(report.latency_definition) << "\n\n"
         << "## Options\n\n"
         << "| Field | Value |\n|---|---:|\n"
         << "| Seed | " << report.options.seed << " |\n"
         << "| Messages | " << report.options.messages << " |\n"
         << "| Warmup | " << report.options.warmup << " |\n"
         << "| Repetitions | " << report.options.repetitions << " |\n"
         << "| Queue capacity | " << report.options.queue_capacity << " |\n"
         << "| MPSC producers | " << report.options.mpsc_producers << " |\n"
         << "| Report prefix | "
         << markdown_inline(report.options.report_prefix.generic_string())
         << " |\n"
         << "| Require targets | " << bool_text(report.options.require_targets)
         << " |\n\n"
         << "## Environment\n\n"
         << "| Field | Value |\n|---|---|\n"
         << "| OS | " << markdown_inline(report.environment.os) << " |\n"
         << "| Architecture | "
         << markdown_inline(report.environment.architecture) << " |\n"
         << "| CPU | " << markdown_inline(report.environment.cpu) << " |\n"
         << "| Compiler | " << markdown_inline(report.environment.compiler)
         << " |\n"
         << "| Build type | " << markdown_inline(report.environment.build_type)
         << " |\n"
         << "| Source version | "
         << markdown_inline(report.environment.source_version) << " |\n\n"
         << "## Runs\n\n"
         << "| Run | Processed | Accepted | Rejected | Quotes | Orders | "
            "Trade messages | Match trades | Push attempts | Full responses "
            "| Consumed | Elapsed (ns) | Messages/second | Samples | P50 "
            "(ns) | P95 (ns) | P99 (ns) | Reconciled | Invariants OK |\n"
         << "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|"
            "---:|---:|---:|---:|---:|---:|---:|\n";
  for (std::size_t index = 0; index < calculated.runs.size(); ++index) {
    const RunMetrics& run = calculated.runs[index];
    const DerivedMetrics& derived = calculated.run_derived[index];
    output << "| " << index + 1U << " | " << run.processed << " | "
           << run.accepted << " | " << run.rejected << " | "
           << run.quotes << " | " << run.orders << " | "
           << run.trade_messages << " | " << run.match_trades << " | "
           << run.push_attempts << " | " << run.full_responses << " | "
           << run.consumed << " | " << run.elapsed_ns << " | "
           << std::fixed << std::setprecision(3)
           << derived.messages_per_second << " | "
           << run.latency.sample_count << " | " << derived.p50_latency_ns
           << " | " << derived.p95_latency_ns << " | "
           << derived.p99_latency_ns << " | " << bool_text(run.reconciled)
           << " | " << bool_text(run.invariants_ok) << " |\n";
  }

  const RunMetrics& aggregate = calculated.aggregate;
  const DerivedMetrics& derived = aggregate_derived;
  output << "\n## Aggregate\n\n"
         << "| Metric | Value |\n|---|---:|\n"
         << "| Processed | " << aggregate.processed << " |\n"
         << "| Accepted | " << aggregate.accepted << " |\n"
         << "| Rejected | " << aggregate.rejected << " |\n"
         << "| Quotes | " << aggregate.quotes << " |\n"
         << "| Orders | " << aggregate.orders << " |\n"
         << "| Trade messages | " << aggregate.trade_messages << " |\n"
         << "| Match trades | " << aggregate.match_trades << " |\n"
         << "| Push attempts | " << aggregate.push_attempts << " |\n"
         << "| Full responses | " << aggregate.full_responses << " |\n"
         << "| Consumed | " << aggregate.consumed << " |\n"
         << "| Elapsed (ns) | " << aggregate.elapsed_ns << " |\n"
         << "| Messages/second | " << std::fixed << std::setprecision(3)
         << derived.messages_per_second << " |\n"
         << "| Latency samples | " << aggregate.latency.sample_count << " |\n"
         << "| P50 latency (ns) | " << derived.p50_latency_ns << " |\n"
         << "| P95 latency (ns) | " << derived.p95_latency_ns << " |\n"
         << "| P99 latency (ns) | " << derived.p99_latency_ns << " |\n\n"
         << "## Status\n\n"
         << "| Check | Value |\n|---|---:|\n"
         << "| Lock-free | " << bool_text(summary.lock_free) << " |\n"
         << "| Reconciled | " << bool_text(summary.reconciled) << " |\n"
         << "| Invariants OK | " << bool_text(summary.invariants_ok) << " |\n"
         << "| Throughput target (messages/second) | >= "
         << kThroughputTarget << " |\n"
         << "| P99 latency target (ns) | < " << kLatencyTargetP99Ns << " |\n"
         << "| Throughput target met | "
         << bool_text(summary.throughput_target_met) << " |\n"
         << "| Latency target met | "
         << bool_text(summary.latency_target_met) << " |\n"
         << "| Combined pass | " << bool_text(summary.combined_pass)
         << " |\n";

  if (!output) {
    error = "could not render Markdown report";
    return false;
  }
  return write_atomically(report_prefix, ".md", output.str(), error);
}

}  // namespace matching_engine
