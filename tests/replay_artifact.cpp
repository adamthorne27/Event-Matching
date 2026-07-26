#include "replay_artifact.h"

#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include "matching_engine/parser.h"

namespace matching_engine::test_support {
namespace {

char side_code(Side side) {
  if (side == Side::Buy) {
    return 'B';
  }
  if (side == Side::Sell) {
    return 'S';
  }
  throw std::invalid_argument("replay artifact event has invalid side");
}

void write_event(std::ostream& output, const Event& event) {
  switch (event.type) {
    case EventType::Quote:
      output << "Q," << event.sequence << ',' << side_code(event.side) << ','
             << event.price << ',' << event.quantity << '\n';
      return;
    case EventType::Add:
      output << "A," << event.sequence << ',' << event.order_id << ','
             << side_code(event.side) << ',' << event.price << ','
             << event.quantity << '\n';
      return;
    case EventType::Cancel:
      output << "C," << event.sequence << ',' << event.order_id << '\n';
      return;
    case EventType::Modify:
      output << "M," << event.sequence << ',' << event.order_id << ','
             << event.price << ',' << event.quantity << '\n';
      return;
    case EventType::Execute:
      output << "E," << event.sequence << ',' << event.order_id << ','
             << event.quantity << '\n';
      return;
    case EventType::Gap:
      output << "G," << event.sequence << ',' << event.auxiliary << '\n';
      return;
    case EventType::Malformed:
      throw std::invalid_argument(
          "malformed events cannot be serialized without original bytes");
  }
  throw std::invalid_argument("unsupported replay artifact event type");
}

void verify_round_trip(const std::filesystem::path& path,
                       std::span<const Event> expected) {
  std::ifstream input{path};
  if (!input.is_open()) {
    throw std::runtime_error("failed to reopen replay artifact");
  }
  const std::vector<ParsedLine> parsed = parse_stream(input);
  if (input.bad() || parsed.size() != expected.size()) {
    throw std::runtime_error("replay artifact did not round-trip");
  }
  for (std::size_t index = 0; index < parsed.size(); ++index) {
    if (parsed[index].parse_code != ApplyCode::Applied ||
        parsed[index].event != expected[index]) {
      throw std::runtime_error("replay artifact event changed on round-trip");
    }
  }
}

std::string quote(const std::filesystem::path& path) {
  return '"' + path.string() + '"';
}

}  // namespace

ReplayArtifact persist_replay_artifact(std::string_view name,
                                       std::uint64_t seed,
                                       std::span<const Event> events,
                                       std::string_view test_filter) {
  if (name.empty() || name.find('/') != std::string_view::npos ||
      name.find('\\') != std::string_view::npos || test_filter.empty()) {
    throw std::invalid_argument("invalid replay artifact name");
  }

  const std::filesystem::path directory =
      std::filesystem::absolute(MATCHING_ENGINE_REPLAY_ARTIFACT_DIR);
  std::error_code error;
  std::filesystem::create_directories(directory, error);
  if (error) {
    throw std::runtime_error("failed to create replay artifact directory");
  }

  const std::string stem =
      std::string{name} + "-seed-" + std::to_string(seed);
  const std::filesystem::path input_path = directory / (stem + ".csv");
  const std::filesystem::path report_path = directory / (stem + ".report.txt");

  std::ofstream output{input_path, std::ios::binary | std::ios::trunc};
  if (!output.is_open()) {
    throw std::runtime_error("failed to open replay artifact");
  }
  output.imbue(std::locale::classic());
  output << "# matching_engine_replay_v1 seed=" << seed << '\n';
  for (const Event& event : events) {
    write_event(output, event);
  }
  output.flush();
  if (!output) {
    throw std::runtime_error("failed to write replay artifact");
  }
  output.close();

  verify_round_trip(input_path, events);
  error.clear();
  std::filesystem::remove(report_path, error);

  const std::filesystem::path replay_path =
      std::filesystem::absolute(MATCHING_ENGINE_REPLAY_PATH);
  const std::filesystem::path test_path =
      std::filesystem::absolute(MATCHING_ENGINE_TEST_PATH);
  const std::string test_rerun_command =
      quote(test_path) + " --gtest_filter=" + std::string{test_filter};
  const std::string cli_inspection_command =
      quote(replay_path) + " --input " + quote(input_path) + " --report " +
      quote(report_path);
  return ReplayArtifact{input_path, report_path, test_rerun_command,
                        cli_inspection_command};
}

std::string failure_context(std::uint64_t seed, std::size_t event_index,
                            const ReplayArtifact& artifact) {
  std::ostringstream context;
  context.imbue(std::locale::classic());
  context << "seed=" << seed << " event_index=" << event_index
          << " replay_path=" << artifact.input_path
          << " rerun_command=" << artifact.test_rerun_command
          << " cli_inspection_command=" << artifact.cli_inspection_command;
  return context.str();
}

}  // namespace matching_engine::test_support
