#include <gtest/gtest.h>

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

namespace {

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

std::optional<std::uint64_t> first_uint_field(std::string_view text,
                                               std::string_view field) {
  const std::string key = "\"" + std::string(field) + "\": ";
  const std::size_t value_begin = text.find(key);
  if (value_begin == std::string_view::npos) {
    return std::nullopt;
  }
  const char* const begin = text.data() + value_begin + key.size();
  const char* const end = text.data() + text.size();
  std::uint64_t value = 0;
  const std::from_chars_result parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc{}) {
    return std::nullopt;
  }
  return value;
}

std::string_view variant_section(std::string_view json,
                                 std::string_view name,
                                 std::string_view next_name) {
  const std::string marker = "\"" + std::string(name) + "\": {";
  const std::size_t begin = json.find(marker);
  if (begin == std::string_view::npos) {
    return {};
  }
  if (next_name.empty()) {
    return json.substr(begin);
  }
  const std::string next_marker =
      "\"" + std::string(next_name) + "\": {";
  const std::size_t end = json.find(next_marker, begin + marker.size());
  return end == std::string_view::npos ? std::string_view{}
                                       : json.substr(begin, end - begin);
}

}  // namespace

TEST(QueueBenchmarkSmokeTest,
     ReconcilesSixComparableQueueVariants) {
  constexpr std::uint64_t kMessages = 50'000;
  const std::filesystem::path prefix =
      std::filesystem::current_path() / "queue_benchmark_smoke";
  const std::filesystem::path json_path = prefix.string() + ".json";
  const std::filesystem::path markdown_path = prefix.string() + ".md";
  const std::filesystem::path stdout_path = prefix.string() + ".stdout";
  std::error_code cleanup_error;
  std::filesystem::remove(json_path, cleanup_error);
  std::filesystem::remove(markdown_path, cleanup_error);
  std::filesystem::remove(stdout_path, cleanup_error);

  const std::string command =
      "\"" MATCHING_ENGINE_QUEUE_BENCH_PATH
      "\" --seed 42 --messages 50000 --warmup 5000 --repetitions 1 "
      "--queue-capacity 64 --mpsc-producers 4 --report-prefix \"" +
      prefix.string() + "\" > \"" + stdout_path.string() + "\"";
  ASSERT_EQ(std::system(command.c_str()), 0) << command;

  const std::string json = read_file(json_path);
  const std::string markdown = read_file(markdown_path);
  ASSERT_FALSE(json.empty());
  ASSERT_FALSE(markdown.empty());
  EXPECT_EQ(count_occurrences(json, R"("topology":)"), 6U);
  EXPECT_EQ(count_occurrences(markdown, "## Variant: "), 6U);
  EXPECT_NE(json.find(R"("messages": 50000)"), std::string::npos);
  EXPECT_NE(json.find(R"("warmup": 5000)"), std::string::npos);
  EXPECT_NE(json.find(R"("repetitions": 1)"), std::string::npos);
  EXPECT_NE(json.find(R"("queue_capacity": 64)"), std::string::npos);
  EXPECT_NE(json.find(R"("payload_size_bytes": 64)"), std::string::npos);
  EXPECT_EQ(json.find(R"("targets":)"), std::string::npos);
  EXPECT_EQ(json.find(R"("combined_pass":)"), std::string::npos);

  struct VariantExpectation {
    std::string_view name;
    std::string_view next_name;
    std::string_view topology;
    std::string_view memory_order;
    std::uint32_t producer_count;
    bool mutex;
  };
  constexpr VariantExpectation variants[] = {
      {"spsc_acquire_release", "spsc_seq_cst", "spsc",
       "acquire_release", 1, false},
      {"spsc_seq_cst", "mutex_spsc", "spsc", "seq_cst", 1, false},
      {"mutex_spsc", "mpsc_acquire_release", "spsc", "mutex", 1,
       true},
      {"mpsc_acquire_release", "mpsc_seq_cst", "mpsc",
       "acquire_release", 4, false},
      {"mpsc_seq_cst", "mutex_mpsc", "mpsc", "seq_cst", 4, false},
      {"mutex_mpsc", "", "mpsc", "mutex", 4, true},
  };

  for (const VariantExpectation& variant : variants) {
    SCOPED_TRACE(variant.name);
    const std::string_view section =
        variant_section(json, variant.name, variant.next_name);
    ASSERT_FALSE(section.empty());
    EXPECT_NE(section.find("\"topology\": \"" +
                           std::string(variant.topology) + "\""),
              std::string_view::npos);
    EXPECT_NE(section.find("\"memory_order\": \"" +
                           std::string(variant.memory_order) + "\""),
              std::string_view::npos);
    EXPECT_NE(section.find("\"producer_count\": " +
                           std::to_string(variant.producer_count)),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("child_seeds": [)"),
              std::string_view::npos);

    const auto processed = first_uint_field(section, "processed");
    const auto accepted = first_uint_field(section, "accepted");
    const auto rejected = first_uint_field(section, "rejected");
    const auto attempts = first_uint_field(section, "push_attempts");
    const auto full = first_uint_field(section, "full_responses");
    const auto consumed = first_uint_field(section, "consumed");
    const auto samples = first_uint_field(section, "latency_sample_count");
    ASSERT_TRUE(processed.has_value());
    ASSERT_TRUE(accepted.has_value());
    ASSERT_TRUE(rejected.has_value());
    ASSERT_TRUE(attempts.has_value());
    ASSERT_TRUE(full.has_value());
    ASSERT_TRUE(consumed.has_value());
    ASSERT_TRUE(samples.has_value());
    EXPECT_EQ(*processed, kMessages);
    EXPECT_EQ(*accepted + *rejected, *processed);
    EXPECT_EQ(*accepted, *consumed);
    EXPECT_EQ(*attempts, *accepted + *full);
    EXPECT_EQ(*samples, kMessages);

    EXPECT_NE(section.find(R"("attempts_reconcile": true)"),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("delivery_reconciles": true)"),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("exact_once": true)"),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("per_producer_order": true)"),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("reconciled": true)"),
              std::string_view::npos);
    EXPECT_NE(section.find(R"("invariants_ok": true)"),
              std::string_view::npos);
    if (variant.mutex) {
      EXPECT_NE(section.find(R"("lock_free": false)"),
                std::string_view::npos);
    } else {
      EXPECT_TRUE(section.find(R"("lock_free": true)") !=
                      std::string_view::npos ||
                  section.find(R"("lock_free": false)") !=
                      std::string_view::npos);
    }

    EXPECT_NE(markdown.find("## Variant: " + std::string(variant.name)),
              std::string::npos);
  }
}
