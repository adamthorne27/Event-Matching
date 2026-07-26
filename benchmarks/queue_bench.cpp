#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "matching_engine/benchmark.h"
#include "matching_engine/queue_benchmark.h"

namespace {

using namespace matching_engine;

constexpr std::array<std::string_view, 6> kVariantNames{
    "spsc_acquire_release", "spsc_seq_cst", "mutex_spsc",
    "mpsc_acquire_release", "mpsc_seq_cst", "mutex_mpsc"};

struct VariantEvidence {
  BenchmarkSummary summary;
  RunMetrics aggregate;
};

const char* bool_text(bool value) { return value ? "true" : "false"; }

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

std::string markdown_text(std::string_view value) {
  std::string escaped;
  escaped.reserve(value.size());
  for (const char character : value) {
    if (character == '\n' || character == '\r' || character == '\t') {
      escaped.push_back(' ');
    } else if (character == '|') {
      escaped += "\\|";
    } else {
      escaped.push_back(character);
    }
  }
  return escaped;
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

void add_run_to_aggregate(const RunMetrics& run, RunMetrics& aggregate) {
  aggregate.processed += run.processed;
  aggregate.accepted += run.accepted;
  aggregate.rejected += run.rejected;
  aggregate.quotes += run.quotes;
  aggregate.orders += run.orders;
  aggregate.trade_messages += run.trade_messages;
  aggregate.match_trades += run.match_trades;
  aggregate.push_attempts += run.push_attempts;
  aggregate.full_responses += run.full_responses;
  aggregate.consumed += run.consumed;
  aggregate.elapsed_ns += run.elapsed_ns;
  aggregate.latency.sample_count += run.latency.sample_count;
}

bool collect_evidence(const std::vector<QueueVariantResult>& results,
                      const BenchmarkOptions& options,
                      std::vector<VariantEvidence>& evidence,
                      std::string& error) {
  if (results.size() != kVariantNames.size()) {
    error = "queue runner returned " + std::to_string(results.size()) +
            " variants; expected 6";
    return false;
  }

  evidence.clear();
  evidence.reserve(results.size());
  const std::string& latency_definition =
      results.front().report.latency_definition;
  if (latency_definition.empty()) {
    error = "queue runner returned an empty latency definition";
    return false;
  }

  for (std::size_t index = 0; index < results.size(); ++index) {
    const QueueVariantResult& result = results[index];
    if (result.name != kVariantNames[index]) {
      error = "queue runner variant order mismatch at index " +
              std::to_string(index);
      return false;
    }
    if (result.report.name != result.name ||
        result.report.latency_definition != latency_definition) {
      error = "queue runner report metadata mismatch for " + result.name;
      return false;
    }
    if (result.report.runs.size() != options.repetitions) {
      error = "queue runner repetition count mismatch for " + result.name;
      return false;
    }

    VariantEvidence variant;
    variant.summary = summarize_report(result.report);
    if (!variant.summary.valid) {
      error = result.name + ": " + variant.summary.error;
      return false;
    }
    if (!result.attempts_reconcile || !result.delivery_reconciles ||
        !result.exact_once || !result.per_producer_order ||
        !result.report.reconciled || !result.report.invariants_ok ||
        !variant.summary.reconciled || !variant.summary.invariants_ok) {
      error = "queue runner evidence failed for " + result.name;
      return false;
    }
    for (const RunMetrics& run : result.report.runs) {
      add_run_to_aggregate(run, variant.aggregate);
    }
    evidence.push_back(std::move(variant));
  }
  return true;
}

void write_json_environment(std::ostream& output,
                            const Environment& environment) {
  output << "  \"environment\": {\n    \"os\": ";
  write_json_string(output, environment.os);
  output << ",\n    \"architecture\": ";
  write_json_string(output, environment.architecture);
  output << ",\n    \"cpu\": ";
  write_json_string(output, environment.cpu);
  output << ",\n    \"compiler\": ";
  write_json_string(output, environment.compiler);
  output << ",\n    \"build_type\": ";
  write_json_string(output, environment.build_type);
  output << ",\n    \"source_version\": ";
  write_json_string(output, environment.source_version);
  output << "\n  },\n";
}

void write_json_raw_metrics(std::ostream& output, const RunMetrics& metrics,
                            std::string_view indent,
                            bool include_histogram,
                            bool include_status,
                            bool trailing_comma = false) {
  output << indent << "\"processed\": " << metrics.processed << ",\n"
         << indent << "\"accepted\": " << metrics.accepted << ",\n"
         << indent << "\"rejected\": " << metrics.rejected << ",\n"
         << indent << "\"quotes\": " << metrics.quotes << ",\n"
         << indent << "\"orders\": " << metrics.orders << ",\n"
         << indent << "\"trade_messages\": " << metrics.trade_messages
         << ",\n"
         << indent << "\"match_trades\": " << metrics.match_trades
         << ",\n"
         << indent << "\"push_attempts\": " << metrics.push_attempts
         << ",\n"
         << indent << "\"full_responses\": " << metrics.full_responses
         << ",\n"
         << indent << "\"consumed\": " << metrics.consumed << ",\n"
         << indent << "\"elapsed_ns\": " << metrics.elapsed_ns << ",\n"
         << indent << "\"latency_sample_count\": "
         << metrics.latency.sample_count;
  if (include_histogram) {
    output << ",\n" << indent << "\"latency_histogram_ns\": ";
    write_json_histogram(output, metrics.latency);
  }
  if (include_status) {
    output << ",\n"
           << indent << "\"reconciled\": "
           << bool_text(metrics.reconciled) << ",\n"
           << indent << "\"invariants_ok\": "
           << bool_text(metrics.invariants_ok);
  }
  if (trailing_comma) {
    output << ',';
  }
  output << '\n';
}

void write_json_variant(std::ostream& output,
                        const QueueVariantResult& result,
                        const VariantEvidence& evidence) {
  output << "      \"topology\": ";
  write_json_string(output, result.topology);
  output << ",\n      \"memory_order\": ";
  write_json_string(output, result.memory_order);
  output << ",\n      \"producer_count\": " << result.producer_count
         << ",\n      \"child_seeds\": [";
  for (std::size_t index = 0; index < result.child_seeds.size(); ++index) {
    if (index != 0) {
      output << ", ";
    }
    output << result.child_seeds[index];
  }
  output << "],\n"
         << "      \"lock_free\": " << bool_text(evidence.summary.lock_free)
         << ",\n"
         << "      \"attempts_reconcile\": "
         << bool_text(result.attempts_reconcile) << ",\n"
         << "      \"delivery_reconciles\": "
         << bool_text(result.delivery_reconciles) << ",\n"
         << "      \"exact_once\": " << bool_text(result.exact_once)
         << ",\n"
         << "      \"per_producer_order\": "
         << bool_text(result.per_producer_order) << ",\n"
         << "      \"reconciled\": "
         << bool_text(evidence.summary.reconciled) << ",\n"
         << "      \"invariants_ok\": "
         << bool_text(evidence.summary.invariants_ok) << ",\n"
         << "      \"runs\": [";

  for (std::size_t index = 0; index < result.report.runs.size(); ++index) {
    output << (index == 0 ? "\n" : ",\n")
           << "        {\n          \"run\": " << index + 1U << ",\n";
    write_json_raw_metrics(output, result.report.runs[index], "          ",
                           true, true);
    output << "        }";
  }
  if (!result.report.runs.empty()) {
    output << '\n';
  }
  output << "      ],\n      \"aggregate\": {\n";
  write_json_raw_metrics(output, evidence.aggregate, "        ", false,
                         false, true);
  output << "        \"messages_per_second\": " << std::fixed
         << std::setprecision(3) << evidence.summary.messages_per_second
         << ",\n"
         << "        \"p50_latency_ns\": "
         << evidence.summary.p50_latency_ns << ",\n"
         << "        \"p95_latency_ns\": "
         << evidence.summary.p95_latency_ns << ",\n"
         << "        \"p99_latency_ns\": "
         << evidence.summary.p99_latency_ns << "\n"
         << "      }\n";
}

bool render_json(const BenchmarkOptions& options,
                 const std::vector<QueueVariantResult>& results,
                 const std::vector<VariantEvidence>& evidence,
                 std::string& contents, std::string& error) {
  std::ostringstream output;
  output.imbue(std::locale::classic());
  output << "{\n  \"format_version\": 1,\n"
         << "  \"benchmark\": \"queue_comparison\",\n";
  write_json_environment(output, results.front().report.environment);
  output << "  \"options\": {\n"
         << "    \"seed\": " << options.seed << ",\n"
         << "    \"messages\": " << options.messages << ",\n"
         << "    \"warmup\": " << options.warmup << ",\n"
         << "    \"repetitions\": " << options.repetitions << ",\n"
         << "    \"queue_capacity\": " << options.queue_capacity << ",\n"
         << "    \"mpsc_producers\": " << options.mpsc_producers
         << "\n  },\n"
         << "  \"payload_size_bytes\": " << sizeof(QueuePayload) << ",\n"
         << "  \"latency_definition\": ";
  write_json_string(output, results.front().report.latency_definition);
  output << ",\n  \"variants\": {\n";
  for (std::size_t index = 0; index < results.size(); ++index) {
    if (index != 0) {
      output << ",\n";
    }
    output << "    ";
    write_json_string(output, results[index].name);
    output << ": {\n";
    write_json_variant(output, results[index], evidence[index]);
    output << "    }";
  }
  output << "\n  }\n}\n";

  if (!output) {
    error = "could not render queue comparison JSON";
    return false;
  }
  contents = output.str();
  return true;
}

void write_markdown_variant(std::ostream& output,
                            const QueueVariantResult& result,
                            const VariantEvidence& evidence) {
  const RunMetrics& aggregate = evidence.aggregate;
  output << "## Variant: " << markdown_text(result.name) << "\n\n"
         << "| Field | Value |\n|---|---:|\n"
         << "| Topology | " << markdown_text(result.topology) << " |\n"
         << "| Memory order | " << markdown_text(result.memory_order)
         << " |\n"
         << "| Producer count | " << result.producer_count << " |\n"
         << "| Child seeds | ";
  for (std::size_t index = 0; index < result.child_seeds.size(); ++index) {
    if (index != 0) {
      output << ", ";
    }
    output << result.child_seeds[index];
  }
  output << " |\n"
         << "| Processed | " << aggregate.processed << " |\n"
         << "| Accepted | " << aggregate.accepted << " |\n"
         << "| Rejected | " << aggregate.rejected << " |\n"
         << "| Quotes | " << aggregate.quotes << " |\n"
         << "| Orders | " << aggregate.orders << " |\n"
         << "| Trade messages | " << aggregate.trade_messages << " |\n"
         << "| Match trades | " << aggregate.match_trades << " |\n"
         << "| Push attempts | " << aggregate.push_attempts << " |\n"
         << "| Full responses (backpressure) | "
         << aggregate.full_responses << " |\n"
         << "| Consumed | " << aggregate.consumed << " |\n"
         << "| Elapsed (ns) | " << aggregate.elapsed_ns << " |\n"
         << "| Latency samples | " << aggregate.latency.sample_count
         << " |\n"
         << "| Messages/second | " << std::fixed << std::setprecision(3)
         << evidence.summary.messages_per_second << " |\n"
         << "| P50 latency (ns) | " << evidence.summary.p50_latency_ns
         << " |\n"
         << "| P95 latency (ns) | " << evidence.summary.p95_latency_ns
         << " |\n"
         << "| P99 latency (ns) | " << evidence.summary.p99_latency_ns
         << " |\n"
         << "| Lock-free | " << bool_text(evidence.summary.lock_free)
         << " |\n"
         << "| Attempts reconcile | "
         << bool_text(result.attempts_reconcile) << " |\n"
         << "| Delivery reconciles | "
         << bool_text(result.delivery_reconciles) << " |\n"
         << "| Exact once | " << bool_text(result.exact_once) << " |\n"
         << "| Per-producer order | "
         << bool_text(result.per_producer_order) << " |\n"
         << "| Reconciled | " << bool_text(evidence.summary.reconciled)
         << " |\n"
         << "| Invariants OK | "
         << bool_text(evidence.summary.invariants_ok) << " |\n\n";
}

bool render_markdown(const BenchmarkOptions& options,
                     const std::vector<QueueVariantResult>& results,
                     const std::vector<VariantEvidence>& evidence,
                     std::string& contents, std::string& error) {
  const Environment& environment = results.front().report.environment;
  std::ostringstream output;
  output.imbue(std::locale::classic());
  output << "# Queue Comparison Benchmark\n\n"
         << "Format version: 1\n\n"
         << "Latency definition: "
         << markdown_text(results.front().report.latency_definition)
         << "\n\n"
         << "## Environment\n\n"
         << "| Field | Value |\n|---|---|\n"
         << "| OS | " << markdown_text(environment.os) << " |\n"
         << "| Architecture | " << markdown_text(environment.architecture)
         << " |\n"
         << "| CPU | " << markdown_text(environment.cpu) << " |\n"
         << "| Compiler | " << markdown_text(environment.compiler) << " |\n"
         << "| Build type | " << markdown_text(environment.build_type)
         << " |\n"
         << "| Source version | " << markdown_text(environment.source_version)
         << " |\n\n"
         << "## Options\n\n"
         << "| Field | Value |\n|---|---:|\n"
         << "| Seed | " << options.seed << " |\n"
         << "| Messages | " << options.messages << " |\n"
         << "| Warmup | " << options.warmup << " |\n"
         << "| Repetitions | " << options.repetitions << " |\n"
         << "| Queue capacity | " << options.queue_capacity << " |\n"
         << "| MPSC producers | " << options.mpsc_producers << " |\n"
         << "| Payload size (bytes) | " << sizeof(QueuePayload) << " |\n\n"
         << "## Methodology\n\n"
         << "Each variant receives the same root seed, measured payload count, "
            "warmup count, repetition count, and queue capacity. SPSC variants "
            "use one producer; MPSC variants use the configured producer count. "
            "Full responses record queue backpressure. Failed-attempt latency "
            "timestamps are discarded, and every measured payload contributes "
            "one latency sample.\n\n";

  for (std::size_t index = 0; index < results.size(); ++index) {
    write_markdown_variant(output, results[index], evidence[index]);
  }
  if (!output) {
    error = "could not render queue comparison Markdown";
    return false;
  }
  contents = output.str();
  return true;
}

void clean_temporary(const std::filesystem::path& temporary_path,
                     std::string& error) {
  std::error_code remove_error;
  std::filesystem::remove(temporary_path, remove_error);
  if (remove_error) {
    error += "; could not remove temporary report: " +
             remove_error.message();
  }
}

bool write_atomically(const std::filesystem::path& report_prefix,
                      std::string_view extension,
                      const std::string& contents, std::string& error) {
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
      clean_temporary(temporary_path, error);
      return false;
    }
  }

  std::ofstream output(temporary_path,
                       std::ios::binary | std::ios::out | std::ios::trunc);
  output.imbue(std::locale::classic());
  if (!output) {
    error = "could not open temporary report: " + temporary_path.string();
    clean_temporary(temporary_path, error);
    return false;
  }
  output << contents;
  output.close();
  if (!output) {
    error = "could not write temporary report: " + temporary_path.string();
    clean_temporary(temporary_path, error);
    return false;
  }

  std::error_code rename_error;
  std::filesystem::rename(temporary_path, final_path, rename_error);
  if (rename_error) {
    error = "could not rename temporary report: " + rename_error.message();
    clean_temporary(temporary_path, error);
    return false;
  }
  return true;
}

int run_benchmark(int argc, char** argv) {
  const OptionsResult parsed = parse_benchmark_options(argc, argv);
  if (!parsed.ok) {
    std::cerr << "error: " << parsed.error << '\n';
    return 2;
  }
  const BenchmarkOptions& options = parsed.value;
  if (options.require_targets) {
    std::cerr << "error: --require-targets is not supported for queue "
                 "comparisons\n";
    return 2;
  }

  const std::vector<QueueVariantResult> results =
      run_all_queue_variants(options);
  std::vector<VariantEvidence> evidence;
  std::string error;
  if (!collect_evidence(results, options, evidence, error)) {
    std::cerr << "error: " << error << '\n';
    return 3;
  }

  std::string json;
  std::string markdown;
  if (!render_json(options, results, evidence, json, error) ||
      !render_markdown(options, results, evidence, markdown, error) ||
      !write_atomically(options.report_prefix, ".json", json, error) ||
      !write_atomically(options.report_prefix, ".md", markdown, error)) {
    std::cerr << "error: " << error << '\n';
    return 2;
  }

  for (std::size_t index = 0; index < results.size(); ++index) {
    const QueueVariantResult& result = results[index];
    const VariantEvidence& variant = evidence[index];
    std::cout << "variant=" << result.name
              << " producers=" << result.producer_count
              << " messages_per_second=" << std::fixed
              << std::setprecision(3) << variant.summary.messages_per_second
              << " p50_ns=" << variant.summary.p50_latency_ns
              << " p95_ns=" << variant.summary.p95_latency_ns
              << " p99_ns=" << variant.summary.p99_latency_ns
              << " full_responses=" << variant.aggregate.full_responses
              << " lock_free=" << bool_text(variant.summary.lock_free)
              << " reconciled=" << bool_text(variant.summary.reconciled)
              << '\n';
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
