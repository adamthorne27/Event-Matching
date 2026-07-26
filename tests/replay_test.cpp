#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include "matching_engine/parser.h"
#include "matching_engine/replay.h"

using namespace matching_engine;

namespace {

constexpr ReplayConfig kConfig{{100, 200, 16}, 1, 77};

std::string read_file(const std::filesystem::path& path) {
  std::ifstream input{path};
  return std::string{std::istreambuf_iterator<char>{input},
                     std::istreambuf_iterator<char>{}};
}

}  // namespace

TEST(ReplayTest, AppliesSequencePolicyWithoutMutatingForMalformedOrGap) {
  ReplayEngine engine{kConfig};

  const ProcessOutcome added =
      engine.process(Event::add(1, 7, Side::Buy, 105, 5));
  ASSERT_EQ(added.apply.code, ApplyCode::Applied);
  EXPECT_EQ(added.expected_before, 1U);
  EXPECT_EQ(added.expected_after, 2U);
  const std::uint64_t digest_after_add = engine.book().canonical_digest();

  const ProcessOutcome malformed = engine.process(Event::malformed(123));
  EXPECT_EQ(malformed.apply.code, ApplyCode::Malformed);
  EXPECT_EQ(malformed.expected_before, 2U);
  EXPECT_EQ(malformed.expected_after, 2U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_after_add);

  const ProcessOutcome gap = engine.process(Event::gap(2, 4));
  EXPECT_EQ(gap.apply.code, ApplyCode::Applied);
  EXPECT_EQ(gap.expected_before, 2U);
  EXPECT_EQ(gap.expected_after, 5U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_after_add);

  const ProcessOutcome quote =
      engine.process(Event::quote(5, Side::Sell, 110, 9));
  EXPECT_EQ(quote.apply.code, ApplyCode::Applied);
  EXPECT_EQ(quote.expected_before, 5U);
  EXPECT_EQ(quote.expected_after, 6U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_after_add);

  const ProcessOutcome executed = engine.process(Event::execute(6, 7, 2));
  EXPECT_EQ(executed.apply.code, ApplyCode::Applied);
  EXPECT_EQ(executed.expected_before, 6U);
  EXPECT_EQ(executed.expected_after, 7U);
  ASSERT_TRUE(engine.book().find_order(7).has_value());
  EXPECT_EQ(engine.book().find_order(7)->quantity, 3U);

  const ReplayCounters& counters = engine.counters();
  EXPECT_EQ(counters.processed, 5U);
  EXPECT_EQ(counters.accepted, 4U);
  EXPECT_EQ(counters.rejected, 1U);
  EXPECT_EQ(counters.quotes, 1U);
  EXPECT_EQ(counters.orders, 1U);
  EXPECT_EQ(counters.trades, 1U);
  EXPECT_EQ(counters.controls, 2U);
  EXPECT_EQ(counters.gaps, 1U);
  EXPECT_EQ(counters.malformed, 1U);
  EXPECT_EQ(counters.executions, 0U);
  EXPECT_EQ(counters.processed,
            counters.quotes + counters.orders + counters.trades +
                counters.controls);
  EXPECT_EQ(counters.processed, counters.accepted + counters.rejected);
  EXPECT_TRUE(engine.book().check_invariants().ok);
}

TEST(ReplayTest, RejectsSequenceMismatchWithoutAdvancingOrMutating) {
  ReplayEngine engine{kConfig};
  ASSERT_EQ(engine.process(Event::add(1, 1, Side::Buy, 105, 2)).apply.code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = engine.book().canonical_digest();

  const ProcessOutcome mismatch =
      engine.process(Event::add(3, 2, Side::Sell, 110, 2));

  EXPECT_EQ(mismatch.apply.code, ApplyCode::SequenceMismatch);
  EXPECT_EQ(mismatch.expected_before, 2U);
  EXPECT_EQ(mismatch.expected_after, 2U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_before);
  EXPECT_FALSE(engine.book().find_order(2).has_value());

  const ProcessOutcome resumed = engine.process(Event::cancel(2, 1));
  EXPECT_EQ(resumed.apply.code, ApplyCode::Applied);
  EXPECT_EQ(resumed.expected_after, 3U);
}

TEST(ReplayTest, RejectsInvalidGapsWithoutAdvancingOrMutating) {
  ReplayEngine engine{kConfig};
  ASSERT_EQ(engine.process(Event::add(1, 1, Side::Buy, 105, 2)).apply.code,
            ApplyCode::Applied);
  const std::uint64_t digest_before = engine.book().canonical_digest();

  const ProcessOutcome wrong_expected = engine.process(Event::gap(3, 4));
  EXPECT_EQ(wrong_expected.apply.code, ApplyCode::SequenceMismatch);
  EXPECT_EQ(wrong_expected.expected_before, 2U);
  EXPECT_EQ(wrong_expected.expected_after, 2U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_before);

  const ProcessOutcome backward = engine.process(Event::gap(2, 1));
  EXPECT_EQ(backward.apply.code, ApplyCode::InvalidGap);
  EXPECT_EQ(backward.expected_before, 2U);
  EXPECT_EQ(backward.expected_after, 2U);
  EXPECT_EQ(engine.book().canonical_digest(), digest_before);
}

TEST(ReplayTest, SequenceValidBookRejectionConsumesOneSequence) {
  ReplayEngine engine{kConfig};

  const ProcessOutcome missing = engine.process(Event::cancel(1, 999));

  EXPECT_EQ(missing.apply.code, ApplyCode::MissingOrderId);
  EXPECT_EQ(missing.expected_before, 1U);
  EXPECT_EQ(missing.expected_after, 2U);
  EXPECT_EQ(engine.counters().processed, 1U);
  EXPECT_EQ(engine.counters().rejected, 1U);
}

TEST(ReplayTest, MatchingTradesAreCapturedAndCountedAsExecutions) {
  ReplayEngine engine{kConfig};
  std::array<Trade, 4> storage{};
  TradeBuffer trades{storage.data(), storage.size()};
  ASSERT_EQ(
      engine.process(Event::add(1, 1, Side::Sell, 105, 3), &trades)
          .apply.code,
      ApplyCode::Applied);

  const ProcessOutcome crossed =
      engine.process(Event::add(2, 2, Side::Buy, 105, 3), &trades);

  EXPECT_EQ(crossed.apply.code, ApplyCode::Applied);
  EXPECT_EQ(crossed.apply.trade_count, 1U);
  ASSERT_EQ(trades.size(), 1U);
  EXPECT_EQ(trades[0], (Trade{2, 1, 2, 105, 3}));
  EXPECT_EQ(engine.counters().executions, 1U);
}

TEST(ReplayTest, FinalDigestIncludesQuoteStateAndSeed) {
  const std::array<Event, 1> first_quote{
      Event::quote(1, Side::Buy, 105, 3)};
  const std::array<Event, 1> changed_quote{
      Event::quote(1, Side::Buy, 106, 3)};

  const ReplayRun first = replay_events(first_quote, kConfig);
  const ReplayRun repeated = replay_events(first_quote, kConfig);
  const ReplayRun quote_changed = replay_events(changed_quote, kConfig);
  ReplayConfig other_seed = kConfig;
  other_seed.seed = 78;
  const ReplayRun seed_changed = replay_events(first_quote, other_seed);

  EXPECT_EQ(first.digest, repeated.digest);
  EXPECT_NE(first.digest, quote_changed.digest);
  EXPECT_NE(first.digest, seed_changed.digest);
}

TEST(ReplayTest, RepeatedReplayProducesByteIdenticalCompleteReport) {
  const std::array<Event, 9> events{
      Event::add(1, 1, Side::Buy, 105, 10),
      Event::malformed(123),
      Event::gap(2, 4),
      Event::quote(5, Side::Sell, 110, 8),
      Event::modify(6, 1, 105, 8),
      Event::execute(7, 1, 3),
      Event::cancel(8, 1),
      Event::add(9, 2, Side::Sell, 106, 3),
      Event::add(10, 3, Side::Buy, 106, 3),
  };

  const ReplayRun first = replay_events(events, kConfig);
  const ReplayRun second = replay_events(events, kConfig);

  EXPECT_EQ(first.digest, second.digest);
  EXPECT_EQ(first.counters.processed, events.size());
  EXPECT_EQ(first.counters.accepted, 8U);
  EXPECT_EQ(first.counters.rejected, 1U);
  EXPECT_EQ(first.counters.executions, 1U);
  EXPECT_EQ(first.text, second.text);
  EXPECT_EQ(first.text.find("matching_engine_replay_v1\n"), 0U);
  EXPECT_NE(first.text.find("config min_price=100 max_price=200 "),
            std::string::npos);
  EXPECT_NE(first.text.find("event index=0 type=Add class=Order"),
            std::string::npos);
  EXPECT_NE(first.text.find(
                "trade event_index=8 trade_index=0 sequence=10 maker_id=2 "
                "taker_id=3 price=106 quantity=3"),
            std::string::npos);
  EXPECT_NE(first.text.find("counters processed=9 accepted=8 rejected=1"),
            std::string::npos);
  EXPECT_NE(first.text.find("book_digest="), std::string::npos);
  EXPECT_NE(first.text.find("final_digest="), std::string::npos);
  EXPECT_NE(first.text.find("invariant ok=1"), std::string::npos);
}

TEST(ReplayTest, FixtureCoversEveryEventTypeAndReplaysDeterministically) {
  std::ifstream input{MATCHING_ENGINE_SOURCE_DIR "/fixtures/replay_v1.csv"};
  ASSERT_TRUE(input.is_open());
  const std::vector<ParsedLine> parsed = parse_stream(input);
  ASSERT_GE(parsed.size(), 7U);

  std::array<bool, 7> seen{};
  std::vector<Event> events;
  events.reserve(parsed.size());
  for (const ParsedLine& line : parsed) {
    const std::size_t type = static_cast<std::size_t>(line.event.type);
    ASSERT_LT(type, seen.size());
    seen[type] = true;
    events.push_back(line.event);
  }
  for (const bool present : seen) {
    EXPECT_TRUE(present);
  }

  constexpr ReplayConfig fixture_config{{1, 100'000, 65'536}, 1, 0};
  const ReplayRun first = replay_events(events, fixture_config);
  const ReplayRun second = replay_events(events, fixture_config);
  EXPECT_EQ(first.text, second.text);
  EXPECT_EQ(first.digest, second.digest);
  EXPECT_EQ(first.counters.processed, events.size());
  EXPECT_EQ(first.counters.malformed, 1U);
  EXPECT_EQ(first.counters.rejected, 1U);
}

TEST(ReplayCliTest, WritesReportAndTreatsMalformedRecordsAsExpectedRejections) {
  const std::filesystem::path report_path{
      MATCHING_ENGINE_BINARY_DIR "/replay_cli_test_report.txt"};
  const std::filesystem::path stdout_path{
      MATCHING_ENGINE_BINARY_DIR "/replay_cli_test_stdout.txt"};
  std::error_code error;
  std::filesystem::remove(report_path, error);
  error.clear();
  std::filesystem::remove(stdout_path, error);

  const std::string command =
      "\"" MATCHING_ENGINE_REPLAY_PATH "\" --input \""
      MATCHING_ENGINE_SOURCE_DIR "/fixtures/replay_v1.csv\" --report \"" +
      report_path.string() + "\" > \"" + stdout_path.string() + "\"";

  ASSERT_EQ(std::system(command.c_str()), 0);
  const std::string report = read_file(report_path);
  const std::string stdout_text = read_file(stdout_path);
  EXPECT_EQ(report.find("matching_engine_replay_v1\n"), 0U);
  EXPECT_NE(report.find("malformed=1"), std::string::npos);
  EXPECT_NE(report.find("rejected=1"), std::string::npos);
  EXPECT_NE(report.find("invariant ok=1"), std::string::npos);
  EXPECT_NE(stdout_text.find("digest="), std::string::npos);
  EXPECT_NE(stdout_text.find("processed="), std::string::npos);
  EXPECT_NE(stdout_text.find("rejected=1"), std::string::npos);

  error.clear();
  std::filesystem::remove(report_path, error);
  error.clear();
  std::filesystem::remove(stdout_path, error);
}
