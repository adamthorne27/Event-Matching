#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "matching_engine/workload.h"
#include "replay_artifact.h"

using namespace matching_engine;

namespace {

void expect_counters_equal(const ReplayCounters& actual,
                           const ReplayCounters& expected) {
  EXPECT_EQ(actual.processed, expected.processed);
  EXPECT_EQ(actual.accepted, expected.accepted);
  EXPECT_EQ(actual.rejected, expected.rejected);
  EXPECT_EQ(actual.quotes, expected.quotes);
  EXPECT_EQ(actual.orders, expected.orders);
  EXPECT_EQ(actual.trades, expected.trades);
  EXPECT_EQ(actual.controls, expected.controls);
  EXPECT_EQ(actual.gaps, expected.gaps);
  EXPECT_EQ(actual.malformed, expected.malformed);
  EXPECT_EQ(actual.executions, expected.executions);
}

}  // namespace

TEST(WorkloadTest, SameSeedProducesIdenticalEventsAndExpectedCounts) {
  WorkloadConfig config{.seed = 42, .messages = 10'000};

  const GeneratedWorkload first = generate_workload(config);
  const GeneratedWorkload second = generate_workload(config);

  ASSERT_EQ(first.events.size(), second.events.size());
  EXPECT_EQ(first.events, second.events);
  expect_counters_equal(first.expected_classes, second.expected_classes);
}

TEST(WorkloadTest, DifferentSeedsChangeGeneratedEvents) {
  WorkloadConfig first_config{.seed = 42, .messages = 1'000};
  WorkloadConfig second_config = first_config;
  second_config.seed = 43;

  const GeneratedWorkload first = generate_workload(first_config);
  const GeneratedWorkload second = generate_workload(second_config);

  EXPECT_NE(first.events, second.events);
}

TEST(WorkloadTest, RejectsActionRatiosThatDoNotTotalOneHundred) {
  WorkloadConfig config;
  config.quote_percent = 39;

  try {
    (void)generate_workload(config);
    FAIL() << "expected invalid workload ratios to be rejected";
  } catch (const std::invalid_argument& error) {
    EXPECT_STREQ(error.what(), "invalid workload configuration");
  }
}

TEST(WorkloadTest, RejectsAggressiveAddRatioAboveOneHundred) {
  WorkloadConfig config;
  config.aggressive_add_percent = 101;

  try {
    (void)generate_workload(config);
    FAIL() << "expected invalid aggressive-add ratio to be rejected";
  } catch (const std::invalid_argument& error) {
    EXPECT_STREQ(error.what(), "invalid workload configuration");
  }
}

TEST(WorkloadTest, RejectsZeroMessagesAndZeroBookCapacity) {
  WorkloadConfig zero_messages;
  zero_messages.messages = 0;
  WorkloadConfig zero_capacity;
  zero_capacity.book.max_orders = 0;

  for (const WorkloadConfig& config : {zero_messages, zero_capacity}) {
    try {
      (void)generate_workload(config);
      FAIL() << "expected nonpositive workload size to be rejected";
    } catch (const std::invalid_argument& error) {
      EXPECT_STREQ(error.what(), "invalid workload configuration");
    }
  }
}

TEST(WorkloadTest, HeadlineStreamIsValidAndExercisesEveryMessageClass) {
  WorkloadConfig config{.seed = 42, .messages = 100'000};
  const GeneratedWorkload workload = generate_workload(config);
  ASSERT_EQ(workload.events.size(), config.messages);
  const test_support::ReplayArtifact artifact =
      test_support::persist_replay_artifact("headline-seeded-workload",
                                            config.seed, workload.events,
                                            "WorkloadTest."
                                            "HeadlineStreamIsValidAndExercises"
                                            "EveryMessageClass");
  ASSERT_TRUE(std::filesystem::is_regular_file(artifact.input_path));

  ReplayEngine engine{{config.book, 1, config.seed}};
  std::uint64_t quote_events = 0;
  std::uint64_t add_events = 0;
  std::uint64_t cancel_events = 0;
  std::uint64_t modify_events = 0;
  std::uint64_t execute_events = 0;
  for (std::size_t index = 0; index < workload.events.size(); ++index) {
    SCOPED_TRACE(
        test_support::failure_context(config.seed, index, artifact));
    const Event& event = workload.events[index];
    const ProcessOutcome outcome = engine.process(event);
    ASSERT_EQ(outcome.apply.code, ApplyCode::Applied)
        << "event_index=" << index << " event_type="
        << static_cast<std::uint32_t>(event.type);
    switch (event.type) {
      case EventType::Quote:
        ++quote_events;
        break;
      case EventType::Add:
        ++add_events;
        break;
      case EventType::Cancel:
        ++cancel_events;
        break;
      case EventType::Modify:
        ++modify_events;
        break;
      case EventType::Execute:
        ++execute_events;
        break;
      case EventType::Gap:
      case EventType::Malformed:
        FAIL() << "headline workload emitted a control event";
        break;
    }
  }

  SCOPED_TRACE(test_support::failure_context(
      config.seed, workload.events.size() - 1U, artifact));

  EXPECT_GT(quote_events, 0U);
  EXPECT_GT(add_events, 0U);
  EXPECT_GT(cancel_events, 0U);
  EXPECT_GT(modify_events, 0U);
  EXPECT_GT(execute_events, 0U);
  EXPECT_GT(engine.counters().quotes, 0U);
  EXPECT_GT(engine.counters().orders, 0U);
  EXPECT_GT(engine.counters().trades, 0U);
  EXPECT_GT(engine.counters().executions, 0U);
  EXPECT_EQ(engine.counters().rejected, 0U);
  expect_counters_equal(engine.counters(), workload.expected_classes);
  const InvariantResult invariant = engine.book().check_invariants();
  EXPECT_TRUE(invariant.ok) << "invariant=" << invariant.invariant
                            << " expected=" << invariant.expected
                            << " observed=" << invariant.observed;
}

TEST(WorkloadTest, AddHeavyLongStreamStaysWithinSmallBookCapacity) {
  WorkloadConfig config{
      .seed = 7,
      .messages = 100'000,
      .book = {9'995, 10'005, 8},
      .quote_percent = 10,
      .add_percent = 70,
      .cancel_percent = 5,
      .modify_percent = 5,
      .execute_percent = 10,
      .aggressive_add_percent = 20,
  };
  const GeneratedWorkload workload = generate_workload(config);
  const test_support::ReplayArtifact artifact =
      test_support::persist_replay_artifact("add-heavy-seeded-workload",
                                            config.seed, workload.events,
                                            "WorkloadTest."
                                            "AddHeavyLongStreamStaysWithinSmall"
                                            "BookCapacity");
  ASSERT_TRUE(std::filesystem::is_regular_file(artifact.input_path));
  ReplayEngine engine{{config.book, 1, config.seed}};

  for (std::size_t index = 0; index < workload.events.size(); ++index) {
    SCOPED_TRACE(
        test_support::failure_context(config.seed, index, artifact));
    const ProcessOutcome outcome = engine.process(workload.events[index]);
    ASSERT_EQ(outcome.apply.code, ApplyCode::Applied)
        << "event_index=" << index;
    ASSERT_LE(engine.book().live_orders(), config.book.max_orders)
        << "event_index=" << index;
  }

  SCOPED_TRACE(test_support::failure_context(
      config.seed, workload.events.size() - 1U, artifact));

  EXPECT_EQ(engine.counters().rejected, 0U);
  expect_counters_equal(engine.counters(), workload.expected_classes);
  EXPECT_TRUE(engine.book().check_invariants().ok);
}

TEST(WorkloadTest, PersistedSeededArtifactReplaysThroughCli) {
  WorkloadConfig config{.seed = 42, .messages = 1'000};
  const GeneratedWorkload workload = generate_workload(config);
  const test_support::ReplayArtifact artifact =
      test_support::persist_replay_artifact("cli-seeded-workload",
                                            config.seed, workload.events,
                                            "WorkloadTest."
                                            "PersistedSeededArtifactReplays"
                                            "ThroughCli");
  const std::string context =
      test_support::failure_context(config.seed, 0, artifact);

  ASSERT_TRUE(std::filesystem::is_regular_file(artifact.input_path));
  EXPECT_NE(context.find("rerun_command="), std::string::npos);
  EXPECT_NE(context.find(
                "--gtest_filter=WorkloadTest."
                "PersistedSeededArtifactReplaysThroughCli"),
            std::string::npos);
  EXPECT_NE(context.find("cli_inspection_command="), std::string::npos);
  ASSERT_EQ(std::system(artifact.cli_inspection_command.c_str()), 0)
      << "seed=" << config.seed
      << " replay_path=" << artifact.input_path
      << " cli_inspection_command=" << artifact.cli_inspection_command;
  EXPECT_TRUE(std::filesystem::is_regular_file(artifact.report_path));
}
