#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "matching_engine/benchmark.h"

using namespace matching_engine;

namespace {

OptionsResult parse(std::initializer_list<const char*> arguments) {
  std::vector<char*> argv;
  argv.reserve(arguments.size());
  for (const char* argument : arguments) {
    argv.push_back(const_cast<char*>(argument));
  }
  return parse_benchmark_options(static_cast<int>(argv.size()), argv.data());
}

void expect_cli_error(std::initializer_list<const char*> arguments,
                      std::string_view expected) {
  const OptionsResult result = parse(arguments);
  EXPECT_FALSE(result.ok);
  EXPECT_EQ(result.error, expected);
}

std::string read_file(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>());
}

std::size_t count_occurrences(std::string_view text,
                              std::string_view needle) {
  std::size_t count = 0;
  std::size_t position = 0;
  while ((position = text.find(needle, position)) != std::string_view::npos) {
    ++count;
    position += needle.size();
  }
  return count;
}

void write_file(const std::filesystem::path& path, std::string_view contents) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  output << contents;
}

BenchmarkReport passing_report() {
  BenchmarkReport report;
  report.name = "engine \"headline\"\n";
  report.latency_definition =
      "enqueue\\apply\n`complete` and ``record``";
  report.options.seed = 7;
  report.options.messages = 4'200'000;
  report.options.warmup = 100'000;
  report.options.repetitions = 2;
  report.options.queue_capacity = 64;
  report.options.mpsc_producers = 4;
  report.options.report_prefix = "reports/a\"b";
  report.options.require_targets = true;
  report.environment = {"Test \"OS\"\n", "test-arch", "CPU\tName",
                        "Compiler\\Name", "Debug", "unversioned"};

  RunMetrics first;
  first.processed = 2'000'000;
  first.accepted = 2'000'000;
  first.quotes = 800'000;
  first.orders = 900'000;
  first.trade_messages = 300'000;
  first.match_trades = 100;
  first.push_attempts = 2'000'010;
  first.full_responses = 10;
  first.consumed = 2'000'000;
  first.elapsed_ns = 400'000'000;
  first.latency = {2'000'000,
                   {{20, 500'000}, {10, 500'000}, {20, 1'000'000}}};
  first.reconciled = true;
  first.invariants_ok = true;

  RunMetrics second;
  second.processed = 2'200'000;
  second.accepted = 2'200'000;
  second.quotes = 900'000;
  second.orders = 1'000'000;
  second.trade_messages = 300'000;
  second.match_trades = 120;
  second.push_attempts = 2'200'005;
  second.full_responses = 5;
  second.consumed = 2'200'000;
  second.elapsed_ns = 600'000'000;
  second.latency = {
      2'200'000, {{20, 1'000'000}, {30, 1'200'000}}};
  second.reconciled = true;
  second.invariants_ok = true;

  report.runs = {first, second};
  report.lock_free = true;
  report.reconciled = true;
  report.invariants_ok = true;
  return report;
}

std::filesystem::path artifact_directory() {
  return std::filesystem::current_path() /
         "benchmark_support_test_artifacts";
}

using ReportWriter = bool (*)(const BenchmarkReport&,
                              const std::filesystem::path&, std::string&);

void expect_report_rejected(const BenchmarkReport& report,
                            std::string_view expected_error,
                            std::string_view artifact_name) {
  const std::filesystem::path prefix =
      artifact_directory() / std::string(artifact_name);
  std::error_code directory_error;
  std::filesystem::create_directories(prefix.parent_path(), directory_error);
  ASSERT_FALSE(directory_error) << directory_error.message();

  struct WriterCase {
    std::string_view extension;
    ReportWriter writer;
  };
  const WriterCase writers[] = {{".json", write_json},
                                {".md", write_markdown}};
  for (const WriterCase& writer : writers) {
    SCOPED_TRACE(writer.extension);
    const std::filesystem::path final_path =
        prefix.string() + std::string(writer.extension);
    const std::filesystem::path temporary_path = final_path.string() + ".tmp";
    write_file(final_path, "original report");
    write_file(temporary_path, "stale temporary report");

    std::string error;
    EXPECT_FALSE(writer.writer(report, prefix, error));
    EXPECT_NE(error.find(expected_error), std::string::npos) << error;
    EXPECT_EQ(read_file(final_path), "original report");
    EXPECT_FALSE(std::filesystem::exists(temporary_path));
  }
}

void expect_histogram_error(const LatencyHistogram& histogram,
                            std::string_view expected_error) {
  try {
    (void)percentile_nearest_rank(histogram, 0.99);
    FAIL() << "expected malformed latency histogram to be rejected";
  } catch (const std::invalid_argument& error) {
    EXPECT_EQ(error.what(), expected_error);
  }
}

}  // namespace

TEST(BenchmarkSupportTest, UsesDocumentedDefaults) {
  const OptionsResult result = parse({"bench"});

  ASSERT_TRUE(result.ok) << result.error;
  EXPECT_EQ(result.value.seed, 42U);
  EXPECT_EQ(result.value.messages, 1'000'000U);
  EXPECT_EQ(result.value.warmup, 100'000U);
  EXPECT_EQ(result.value.repetitions, 3U);
  EXPECT_EQ(result.value.queue_capacity, 1024U);
  EXPECT_EQ(result.value.mpsc_producers, 4U);
  EXPECT_EQ(result.value.report_prefix, "reports/native/run");
  EXPECT_FALSE(result.value.require_targets);
}

TEST(BenchmarkSupportTest, ParsesOnlyExactKnownOptions) {
  const OptionsResult result =
      parse({"bench", "--seed", "9", "--messages", "2000", "--warmup",
             "100", "--repetitions", "5", "--queue-capacity", "64",
             "--mpsc-producers", "8", "--report-prefix", "reports/test",
             "--require-targets"});

  ASSERT_TRUE(result.ok) << result.error;
  EXPECT_EQ(result.value.seed, 9U);
  EXPECT_EQ(result.value.messages, 2'000U);
  EXPECT_EQ(result.value.warmup, 100U);
  EXPECT_EQ(result.value.repetitions, 5U);
  EXPECT_EQ(result.value.queue_capacity, 64U);
  EXPECT_EQ(result.value.mpsc_producers, 8U);
  EXPECT_EQ(result.value.report_prefix, "reports/test");
  EXPECT_TRUE(result.value.require_targets);
}

TEST(BenchmarkSupportTest, RejectsInvalidOptionsWithStableErrors) {
  expect_cli_error({"bench", "--unknown"}, "unknown option: --unknown");
  expect_cli_error({"bench", "--messages"},
                   "missing value for --messages");
  expect_cli_error({"bench", "--messages", "--warmup", "1"},
                   "missing value for --messages");
  expect_cli_error({"bench", "--messages", "12x"},
                   "invalid value for --messages");
  expect_cli_error({"bench", "--repetitions", "4294967296"},
                   "invalid value for --repetitions");
  expect_cli_error({"bench", "--messages", "0"},
                   "--messages must be greater than zero");
  expect_cli_error({"bench", "--repetitions", "0"},
                   "--repetitions must be greater than zero");
  expect_cli_error({"bench", "--queue-capacity", "1"},
                   "--queue-capacity must be at least 2");
  expect_cli_error({"bench", "--queue-capacity", "1000"},
                   "--queue-capacity must be a power of two");
  expect_cli_error({"bench", "--mpsc-producers", "0"},
                   "--mpsc-producers must be greater than zero");
}

TEST(BenchmarkSupportTest, UsesNearestRankPercentiles) {
  const std::vector<std::uint64_t> values{100, 2, 4, 1, 3};

  EXPECT_EQ(percentile_nearest_rank(values, 0.50), 3U);
  EXPECT_EQ(percentile_nearest_rank(values, 0.95), 100U);
  EXPECT_EQ(percentile_nearest_rank(values, 0.99), 100U);
  EXPECT_EQ(percentile_nearest_rank(values, 1.00), 100U);
  EXPECT_EQ(percentile_nearest_rank(std::vector<std::uint64_t>{}, 0.99), 0U);
}

TEST(BenchmarkSupportTest, CompressesAndQueriesExactLatencyHistogram) {
  const LatencyHistogram histogram =
      compress_latency_samples({100, 3, 1, 3, 100, 3});

  ASSERT_EQ(histogram.sample_count, 6U);
  ASSERT_EQ(histogram.buckets.size(), 3U);
  EXPECT_EQ(histogram.buckets[0].latency_ns, 1U);
  EXPECT_EQ(histogram.buckets[0].count, 1U);
  EXPECT_EQ(histogram.buckets[1].latency_ns, 3U);
  EXPECT_EQ(histogram.buckets[1].count, 3U);
  EXPECT_EQ(histogram.buckets[2].latency_ns, 100U);
  EXPECT_EQ(histogram.buckets[2].count, 2U);
  EXPECT_EQ(percentile_nearest_rank(histogram, 0.50), 3U);
  EXPECT_EQ(percentile_nearest_rank(histogram, 0.67), 100U);
  EXPECT_EQ(percentile_nearest_rank(histogram, 0.99), 100U);

  const LatencyHistogram unsorted_with_duplicates{
      6, {{100, 1}, {3, 2}, {100, 1}, {1, 1}, {3, 1}}};
  EXPECT_EQ(percentile_nearest_rank(unsorted_with_duplicates, 0.50), 3U);
  EXPECT_EQ(percentile_nearest_rank(unsorted_with_duplicates, 0.99), 100U);
  EXPECT_EQ(percentile_nearest_rank(LatencyHistogram{}, 0.99), 0U);
}

TEST(BenchmarkSupportTest, HistogramPercentileRejectsMalformedEvidence) {
  const std::uint64_t maximum =
      std::numeric_limits<std::uint64_t>::max();

  expect_histogram_error(
      {1, {}}, "latency histogram is empty but sample_count is nonzero");
  expect_histogram_error(
      {0, {{10, 1}}}, "latency histogram has buckets but sample_count is zero");
  expect_histogram_error(
      {1, {{10, 0}, {20, 1}}},
      "latency histogram contains a zero-count bucket");
  expect_histogram_error(
      {2, {{10, 1}}},
      "latency histogram sample_count does not match bucket counts");
  expect_histogram_error(
      {maximum, {{10, maximum}, {20, 1}}},
      "latency histogram bucket counts overflow");
  expect_histogram_error(
      {maximum, {{10, maximum}, {10, 1}}},
      "latency histogram duplicate bucket count overflow at latency_ns=10");
}

TEST(BenchmarkSupportTest, HistogramPercentileRejectsExhaustedRank) {
  EXPECT_THROW(
      (void)percentile_nearest_rank(
          LatencyHistogram{3, {{10, 1}, {20, 1}}}, 0.99),
      std::invalid_argument);
}

TEST(BenchmarkSupportTest,
     WritersRejectMalformedHistogramsWithoutReplacingDestination) {
  const std::uint64_t maximum =
      std::numeric_limits<std::uint64_t>::max();
  BenchmarkReport report = passing_report();

  report.runs[0].latency = {1, {}};
  expect_report_rejected(
      report, "run 1 latency histogram is empty but sample_count is nonzero",
      "invalid-histogram-empty");

  report = passing_report();
  report.runs[0].latency = {0, {{10, 1}}};
  expect_report_rejected(
      report, "run 1 latency histogram has buckets but sample_count is zero",
      "invalid-histogram-nonempty");

  report = passing_report();
  report.runs[0].latency = {1, {{10, 0}, {20, 1}}};
  expect_report_rejected(
      report, "run 1 latency histogram contains a zero-count bucket",
      "invalid-histogram-zero-count");

  report = passing_report();
  report.runs[0].latency = {2, {{10, 1}}};
  expect_report_rejected(
      report,
      "run 1 latency histogram sample_count does not match bucket counts",
      "invalid-histogram-count-mismatch");

  report = passing_report();
  report.runs[0].latency = {maximum, {{10, maximum}, {20, 1}}};
  expect_report_rejected(
      report, "run 1 latency histogram bucket counts overflow",
      "invalid-histogram-count-overflow");

  report = passing_report();
  report.runs[0].latency = {maximum, {{10, maximum}, {10, 1}}};
  expect_report_rejected(
      report,
      "run 1 latency histogram duplicate bucket count overflow at "
      "latency_ns=10",
      "invalid-histogram-duplicate-overflow");
}

TEST(BenchmarkSupportTest, WritersRejectEveryAggregateCounterOverflow) {
  using CounterMember = std::uint64_t RunMetrics::*;
  struct CounterCase {
    std::string_view name;
    CounterMember member;
  };
  const CounterCase counters[] = {
      {"processed", &RunMetrics::processed},
      {"accepted", &RunMetrics::accepted},
      {"rejected", &RunMetrics::rejected},
      {"quotes", &RunMetrics::quotes},
      {"orders", &RunMetrics::orders},
      {"trade_messages", &RunMetrics::trade_messages},
      {"match_trades", &RunMetrics::match_trades},
      {"push_attempts", &RunMetrics::push_attempts},
      {"full_responses", &RunMetrics::full_responses},
      {"consumed", &RunMetrics::consumed},
      {"elapsed_ns", &RunMetrics::elapsed_ns},
  };

  for (const CounterCase& counter : counters) {
    SCOPED_TRACE(counter.name);
    BenchmarkReport report = passing_report();
    report.runs[0].*counter.member =
        std::numeric_limits<std::uint64_t>::max();
    report.runs[1].*counter.member = 1;
    expect_report_rejected(
        report, "aggregate " + std::string(counter.name) + " overflow",
        "aggregate-overflow-" + std::string(counter.name));
  }
}

TEST(BenchmarkSupportTest, WritersRejectAggregateLatencySampleCountOverflow) {
  BenchmarkReport report = passing_report();
  const std::uint64_t maximum =
      std::numeric_limits<std::uint64_t>::max();
  report.runs[0].latency = {maximum, {{10, maximum}}};
  report.runs[1].latency = {1, {{20, 1}}};

  expect_report_rejected(
      report, "aggregate latency sample_count overflow",
      "aggregate-latency-sample-count-overflow");
}

TEST(BenchmarkSupportTest, WritersRejectPositiveWorkWithZeroElapsedTime) {
  BenchmarkReport report = passing_report();
  report.runs[0].elapsed_ns = 0;

  expect_report_rejected(
      report, "run 1 has processed messages but elapsed_ns is zero",
      "positive-work-zero-time");
}

TEST(BenchmarkSupportTest, WritersRejectInconsistentZeroWorkZeroTime) {
  BenchmarkReport report = passing_report();
  report.runs = {RunMetrics{}};
  report.runs[0].match_trades = 1;

  expect_report_rejected(
      report,
      "run 1 has zero processed and elapsed_ns but nonzero raw evidence",
      "inconsistent-zero-work-zero-time");
}

TEST(BenchmarkSupportTest, WritersAllowConsistentZeroWorkZeroTime) {
  BenchmarkReport report = passing_report();
  report.runs = {RunMetrics{}};
  report.runs[0].reconciled = true;
  report.runs[0].invariants_ok = true;
  const std::filesystem::path prefix =
      artifact_directory() / "consistent-zero-work-zero-time";
  std::string error;

  ASSERT_TRUE(write_json(report, prefix, error)) << error;
  ASSERT_TRUE(write_markdown(report, prefix, error)) << error;
  const std::string json = read_file(prefix.string() + ".json");
  EXPECT_NE(json.find(R"("processed": 0)"), std::string::npos);
  EXPECT_NE(json.find(R"("elapsed_ns": 0)"), std::string::npos);
  EXPECT_NE(json.find(R"("messages_per_second": 0.000)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("latency_histogram_ns": [])"),
            std::string::npos);
  EXPECT_NE(json.find(R"("throughput_target_met": false)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("combined_pass": false)"), std::string::npos);

  const std::string markdown = read_file(prefix.string() + ".md");
  EXPECT_NE(markdown.find("| Processed | 0 |"), std::string::npos);
  EXPECT_NE(markdown.find("| Elapsed (ns) | 0 |"), std::string::npos);
  EXPECT_NE(markdown.find("| Messages/second | 0.000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Throughput target met | false |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Combined pass | false |"), std::string::npos);
}

TEST(BenchmarkSupportTest, UsesExactIntegerThroughputTargetAtUint64Boundary) {
  constexpr std::uint64_t kProcessed = 77'476'325'109'580'032ULL;
  constexpr std::uint64_t kElapsed = 18'446'744'073'709'531'615ULL;
  BenchmarkReport report = passing_report();
  RunMetrics run;
  run.processed = kProcessed;
  run.accepted = kProcessed;
  run.push_attempts = kProcessed;
  run.consumed = kProcessed;
  run.elapsed_ns = kElapsed;
  run.latency = {kProcessed, {{10, kProcessed}}};
  run.reconciled = true;
  run.invariants_ok = true;
  report.runs = {run};
  const std::filesystem::path prefix =
      artifact_directory() / "exact-throughput-boundary";
  std::string error;

  ASSERT_TRUE(write_json(report, prefix, error)) << error;
  ASSERT_TRUE(write_markdown(report, prefix, error)) << error;

  const std::string json = read_file(prefix.string() + ".json");
  EXPECT_NE(json.find(R"("messages_per_second": 4200000.000)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("throughput_target_met": false)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("latency_target_met": true)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("combined_pass": false)"), std::string::npos);

  const std::string markdown = read_file(prefix.string() + ".md");
  EXPECT_NE(markdown.find("| Messages/second | 4200000.000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Throughput target met | false |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Latency target met | true |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Combined pass | false |"), std::string::npos);
}

TEST(BenchmarkSupportTest, SummarizesTheValidatedAggregateUsedByReports) {
  const BenchmarkReport report = passing_report();

  const BenchmarkSummary summary = summarize_report(report);

  ASSERT_TRUE(summary.valid) << summary.error;
  EXPECT_TRUE(summary.error.empty());
  EXPECT_EQ(summary.processed, 4'200'000U);
  EXPECT_EQ(summary.quotes, 1'700'000U);
  EXPECT_EQ(summary.orders, 1'900'000U);
  EXPECT_EQ(summary.trade_messages, 600'000U);
  EXPECT_EQ(summary.match_trades, 220U);
  EXPECT_EQ(summary.elapsed_ns, 1'000'000'000U);
  EXPECT_EQ(summary.messages_per_second, 4'200'000.0L);
  EXPECT_EQ(summary.p50_latency_ns, 20U);
  EXPECT_EQ(summary.p95_latency_ns, 30U);
  EXPECT_EQ(summary.p99_latency_ns, 30U);
  EXPECT_TRUE(summary.throughput_target_met);
  EXPECT_TRUE(summary.latency_target_met);
  EXPECT_TRUE(summary.reconciled);
  EXPECT_TRUE(summary.invariants_ok);
  EXPECT_TRUE(summary.lock_free);
  EXPECT_TRUE(summary.combined_pass);
}

TEST(BenchmarkSupportTest, SummaryRejectsMalformedRawEvidence) {
  BenchmarkReport report = passing_report();
  report.runs[0].latency = {1, {}};

  const BenchmarkSummary summary = summarize_report(report);

  EXPECT_FALSE(summary.valid);
  EXPECT_EQ(summary.error,
            "run 1 latency histogram is empty but sample_count is nonzero");
}

TEST(BenchmarkSupportTest, SharedReportsAllowZeroEngineClassCounters) {
  BenchmarkReport report = passing_report();
  for (RunMetrics& run : report.runs) {
    run.quotes = 0;
    run.orders = 0;
    run.trade_messages = 0;
    run.match_trades = 0;
  }

  const BenchmarkSummary summary = summarize_report(report);

  ASSERT_TRUE(summary.valid) << summary.error;
  EXPECT_EQ(summary.quotes, 0U);
  EXPECT_EQ(summary.orders, 0U);
  EXPECT_EQ(summary.trade_messages, 0U);
  EXPECT_EQ(summary.match_trades, 0U);

  const std::filesystem::path prefix =
      artifact_directory() / "zero-engine-classes";
  std::string error;
  EXPECT_TRUE(write_json(report, prefix, error)) << error;
  EXPECT_TRUE(write_markdown(report, prefix, error)) << error;
}

TEST(BenchmarkSupportTest,
     RejectsReportStatusesThatDisagreeWithPerRunEvidence) {
  BenchmarkReport report = passing_report();
  report.runs[0].reconciled = false;
  BenchmarkSummary summary = summarize_report(report);
  EXPECT_FALSE(summary.valid);
  EXPECT_EQ(summary.error,
            "report reconciled status disagrees with derived run status");
  expect_report_rejected(
      report, "report reconciled status disagrees with derived run status",
      "true-report-false-run-reconciliation");

  report = passing_report();
  report.runs[0].invariants_ok = false;
  summary = summarize_report(report);
  EXPECT_FALSE(summary.valid);
  EXPECT_EQ(summary.error,
            "report invariants_ok status disagrees with derived run status");
  expect_report_rejected(
      report, "report invariants_ok status disagrees with derived run status",
      "true-report-false-run-invariants");

  report = passing_report();
  report.reconciled = false;
  summary = summarize_report(report);
  EXPECT_FALSE(summary.valid);
  EXPECT_EQ(summary.error,
            "report reconciled status disagrees with derived run status");
}

TEST(BenchmarkSupportTest,
     DerivesReconciliationFromEveryRawRunEquation) {
  using Mutator = void (*)(BenchmarkReport&);
  struct EquationCase {
    std::string_view name;
    Mutator mutate;
  };
  const EquationCase cases[] = {
      {"accepted_plus_rejected",
       [](BenchmarkReport& report) { --report.runs[0].accepted; }},
      {"consumed",
       [](BenchmarkReport& report) {
         --report.runs[0].consumed;
         --report.runs[0].push_attempts;
       }},
      {"push_attempts",
       [](BenchmarkReport& report) { --report.runs[0].push_attempts; }},
      {"latency_sample_count",
       [](BenchmarkReport& report) {
         report.runs[0].latency =
             {1'999'999, {{10, 499'999}, {20, 1'500'000}}};
       }},
      {"engine_class_sum",
       [](BenchmarkReport& report) { --report.runs[0].quotes; }},
  };

  for (const EquationCase& equation : cases) {
    SCOPED_TRACE(equation.name);
    BenchmarkReport report = passing_report();
    equation.mutate(report);

    BenchmarkSummary summary = summarize_report(report);

    EXPECT_FALSE(summary.valid);
    EXPECT_EQ(summary.error,
              "report reconciled status disagrees with derived run status");

    report.reconciled = false;
    summary = summarize_report(report);

    ASSERT_TRUE(summary.valid) << summary.error;
    EXPECT_FALSE(summary.reconciled);
    EXPECT_TRUE(summary.invariants_ok);
    EXPECT_FALSE(summary.combined_pass);
  }
}

TEST(BenchmarkSupportTest, DerivesInvariantFailureFromEveryRun) {
  BenchmarkReport report = passing_report();
  report.runs[1].invariants_ok = false;

  BenchmarkSummary summary = summarize_report(report);

  EXPECT_FALSE(summary.valid);
  EXPECT_EQ(summary.error,
            "report invariants_ok status disagrees with derived run status");

  report.invariants_ok = false;
  summary = summarize_report(report);

  ASSERT_TRUE(summary.valid) << summary.error;
  EXPECT_TRUE(summary.reconciled);
  EXPECT_FALSE(summary.invariants_ok);
  EXPECT_FALSE(summary.combined_pass);
}

TEST(BenchmarkSupportTest, CapturesNamedBuildEnvironment) {
  const Environment environment = capture_environment();

  EXPECT_FALSE(environment.os.empty());
  EXPECT_FALSE(environment.architecture.empty());
  EXPECT_FALSE(environment.cpu.empty());
  EXPECT_EQ(environment.cpu.find('\0'), std::string::npos);
  EXPECT_FALSE(environment.compiler.empty());
  EXPECT_FALSE(environment.build_type.empty());
  EXPECT_EQ(environment.source_version, "unversioned");
}

TEST(BenchmarkSupportTest,
     WritesEscapedReconciledJsonAndEquivalentMarkdownFromRawRuns) {
  const std::filesystem::path directory = artifact_directory();
  const std::filesystem::path prefix = directory / "passing-report";
  std::error_code cleanup_error;
  std::filesystem::remove(prefix.string() + ".json", cleanup_error);
  std::filesystem::remove(prefix.string() + ".json.tmp", cleanup_error);
  std::filesystem::remove(prefix.string() + ".md", cleanup_error);
  std::filesystem::remove(prefix.string() + ".md.tmp", cleanup_error);
  const BenchmarkReport report = passing_report();
  std::string error;

  ASSERT_TRUE(write_json(report, prefix, error)) << error;
  ASSERT_TRUE(write_markdown(report, prefix, error)) << error;

  const std::filesystem::path json_path = prefix.string() + ".json";
  const std::filesystem::path markdown_path = prefix.string() + ".md";
  ASSERT_TRUE(std::filesystem::exists(json_path));
  ASSERT_TRUE(std::filesystem::exists(markdown_path));
  EXPECT_FALSE(std::filesystem::exists(json_path.string() + ".tmp"));
  EXPECT_FALSE(std::filesystem::exists(markdown_path.string() + ".tmp"));

  const std::string json = read_file(json_path);
  EXPECT_NE(json.find(R"("name": "engine \"headline\"\n")"),
            std::string::npos);
  EXPECT_NE(json.find(
                R"("latency_definition": "enqueue\\apply\n`complete` and ``record``")"),
            std::string::npos);
  EXPECT_NE(json.find(R"("os": "Test \"OS\"\n")"), std::string::npos);
  EXPECT_NE(json.find(R"("cpu": "CPU\tName")"), std::string::npos);
  EXPECT_EQ(json.find("engine \"headline\"\n"), std::string::npos);
  EXPECT_NE(json.find(R"("processed": 4200000)"), std::string::npos);
  EXPECT_NE(json.find(R"("quotes": 1700000)"), std::string::npos);
  EXPECT_NE(json.find(R"("orders": 1900000)"), std::string::npos);
  EXPECT_NE(json.find(R"("trade_messages": 600000)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("match_trades": 220)"), std::string::npos);
  EXPECT_EQ(json.find(R"("trades":)"), std::string::npos);
  EXPECT_NE(json.find(R"("elapsed_ns": 1000000000)"), std::string::npos);
  EXPECT_NE(json.find(R"("messages_per_second": 4200000.000)"),
            std::string::npos);
  EXPECT_NE(json.find(
                R"("latency_histogram_ns": [[10, 500000], [20, 2500000], [30, 1200000]])"),
            std::string::npos);
  EXPECT_NE(json.find(R"("p50_latency_ns": 20)"), std::string::npos);
  EXPECT_NE(json.find(R"("p95_latency_ns": 30)"), std::string::npos);
  EXPECT_NE(json.find(R"("p99_latency_ns": 30)"), std::string::npos);
  EXPECT_NE(json.find(R"("throughput_target_met": true)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("latency_target_met": true)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("combined_pass": true)"), std::string::npos);

  const std::string markdown = read_file(markdown_path);
  EXPECT_NE(markdown.find(
                "Latency definition: ``` enqueue\\apply `complete` and "
                "``record`` ```"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Processed | 4200000 |"), std::string::npos);
  EXPECT_NE(markdown.find("| Quotes | 1700000 |"), std::string::npos);
  EXPECT_NE(markdown.find("| Orders | 1900000 |"), std::string::npos);
  EXPECT_NE(markdown.find("| Trade messages | 600000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Match trades | 220 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Elapsed (ns) | 1000000000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Messages/second | 4200000.000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| P50 latency (ns) | 20 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| P95 latency (ns) | 30 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| P99 latency (ns) | 30 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Throughput target met | true |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Latency target met | true |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Combined pass | true |"), std::string::npos);
  EXPECT_EQ(markdown.find("latency_histogram_ns"), std::string::npos);
}

TEST(BenchmarkSupportTest, WritesPerRunCorrectnessEvidence) {
  const std::filesystem::path prefix =
      artifact_directory() / "per-run-correctness";
  const BenchmarkReport report = passing_report();
  std::string error;

  ASSERT_TRUE(write_json(report, prefix, error)) << error;
  ASSERT_TRUE(write_markdown(report, prefix, error)) << error;

  const std::string json = read_file(prefix.string() + ".json");
  EXPECT_EQ(count_occurrences(json, R"("reconciled": true)"), 3U);
  EXPECT_EQ(count_occurrences(json, R"("invariants_ok": true)"), 3U);

  const std::string markdown = read_file(prefix.string() + ".md");
  EXPECT_NE(markdown.find("| Reconciled | Invariants OK |"),
            std::string::npos);
  EXPECT_EQ(count_occurrences(markdown, "| true | true |"), 2U);
}

TEST(BenchmarkSupportTest, RecomputesStrictTargetFailuresFromChangedRawRuns) {
  BenchmarkReport report = passing_report();
  RunMetrics& second = report.runs[1];
  second.processed = 2'199'999;
  second.accepted = 2'199'999;
  second.quotes = 899'999;
  second.push_attempts = 2'200'004;
  second.consumed = 2'199'999;
  report.runs[0].latency = {2'000'000, {{35'000, 2'000'000}}};
  second.latency = {2'199'999, {{35'000, 2'199'999}}};

  const std::filesystem::path prefix =
      artifact_directory() / "failing-report";
  std::string error;
  ASSERT_TRUE(write_json(report, prefix, error)) << error;
  ASSERT_TRUE(write_markdown(report, prefix, error)) << error;

  const std::string json = read_file(prefix.string() + ".json");
  EXPECT_NE(json.find(R"("processed": 4199999)"), std::string::npos);
  EXPECT_NE(json.find(R"("messages_per_second": 4199999.000)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("p99_latency_ns": 35000)"), std::string::npos);
  EXPECT_NE(json.find(R"("throughput_target_met": false)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("latency_target_met": false)"),
            std::string::npos);
  EXPECT_NE(json.find(R"("combined_pass": false)"), std::string::npos);

  const std::string markdown = read_file(prefix.string() + ".md");
  EXPECT_NE(markdown.find("| Messages/second | 4199999.000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| P99 latency (ns) | 35000 |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Throughput target met | false |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Latency target met | false |"),
            std::string::npos);
  EXPECT_NE(markdown.find("| Combined pass | false |"), std::string::npos);
}
