#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "matching_engine/event.h"

namespace matching_engine::test_support {

struct ReplayArtifact {
  std::filesystem::path input_path;
  std::filesystem::path report_path;
  std::string test_rerun_command;
  std::string cli_inspection_command;
};

ReplayArtifact persist_replay_artifact(std::string_view name,
                                       std::uint64_t seed,
                                       std::span<const Event> events,
                                       std::string_view test_filter);

std::string failure_context(std::uint64_t seed, std::size_t event_index,
                            const ReplayArtifact& artifact);

}  // namespace matching_engine::test_support
