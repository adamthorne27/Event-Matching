#include <fstream>
#include <iostream>
#include <locale>
#include <string_view>
#include <vector>

#include "matching_engine/parser.h"
#include "matching_engine/replay.h"

namespace {

constexpr matching_engine::ReplayConfig kReplayConfig{
    {1, 100'000, 65'536}, 1, 0};

void print_usage() {
  std::cerr << "usage: matching_engine_replay --input <fixture> --report "
               "<path>\n";
}

}  // namespace

int main(int argc, char** argv) {
  std::cout.imbue(std::locale::classic());
  std::cerr.imbue(std::locale::classic());
  if (argc != 5 || std::string_view{argv[1]} != "--input" ||
      std::string_view{argv[3]} != "--report") {
    print_usage();
    return 2;
  }

  std::ifstream input{argv[2]};
  if (!input.is_open()) {
    std::cerr << "failed to open input\n";
    return 1;
  }
  const std::vector<matching_engine::ParsedLine> parsed =
      matching_engine::parse_stream(input);
  if (input.bad()) {
    std::cerr << "failed to read input\n";
    return 1;
  }

  std::vector<matching_engine::Event> events;
  events.reserve(parsed.size());
  for (const matching_engine::ParsedLine& line : parsed) {
    events.push_back(line.event);
  }

  const matching_engine::ReplayRun run =
      matching_engine::replay_events(events, kReplayConfig);

  matching_engine::ReplayEngine verification{kReplayConfig};
  for (const matching_engine::Event& event : events) {
    verification.process(event);
  }
  const matching_engine::InvariantResult invariant =
      verification.book().check_invariants();

  std::ofstream report{argv[4], std::ios::binary | std::ios::trunc};
  if (!report.is_open()) {
    std::cerr << "failed to open report\n";
    return 1;
  }
  report.write(run.text.data(),
               static_cast<std::streamsize>(run.text.size()));
  report.flush();
  if (!report) {
    std::cerr << "failed to write report\n";
    return 1;
  }

  const matching_engine::ReplayCounters& counters = run.counters;
  std::cout << "digest=" << run.digest
            << " processed=" << counters.processed
            << " accepted=" << counters.accepted
            << " rejected=" << counters.rejected
            << " quotes=" << counters.quotes
            << " orders=" << counters.orders
            << " trades=" << counters.trades
            << " controls=" << counters.controls
            << " gaps=" << counters.gaps
            << " malformed=" << counters.malformed
            << " executions=" << counters.executions << '\n';

  if (!invariant.ok) {
    std::cerr << "invariant failure name=" << invariant.invariant
              << " expected=" << invariant.expected
              << " observed=" << invariant.observed << '\n';
    return 3;
  }
  return 0;
}
