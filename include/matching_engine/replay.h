#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "matching_engine/fnv1a.h"
#include "matching_engine/order_book.h"

namespace matching_engine {

struct ReplayConfig {
  BookConfig book;
  Sequence initial_sequence{1};
  std::uint64_t seed{};
};

struct ReplayCounters {
  std::uint64_t processed{};
  std::uint64_t accepted{};
  std::uint64_t rejected{};
  std::uint64_t quotes{};
  std::uint64_t orders{};
  std::uint64_t trades{};
  std::uint64_t controls{};
  std::uint64_t gaps{};
  std::uint64_t malformed{};
  std::uint64_t executions{};
};

struct ProcessOutcome {
  ApplyOutcome apply;
  Sequence expected_before{};
  Sequence expected_after{};
};

class ReplayEngine {
 public:
  explicit ReplayEngine(ReplayConfig config);
  ProcessOutcome process(const Event& event,
                         TradeBuffer* trades = nullptr) noexcept;
  const OrderBook& book() const noexcept;
  const ReplayCounters& counters() const noexcept;
  std::uint64_t final_digest() const noexcept;

 private:
  struct QuoteState {
    bool present{};
    Price price{};
    Quantity quantity{};
  };

  ReplayConfig config_;
  OrderBook book_;
  std::vector<Trade> trade_storage_;
  TradeBuffer internal_trades_;
  Sequence expected_;
  ReplayCounters counters_;
  QuoteState bid_quote_;
  QuoteState ask_quote_;
  Fnv1a64 replay_hash_;
};

struct ReplayRun {
  ReplayCounters counters;
  std::uint64_t digest{};
  std::string text;
};

ReplayRun replay_events(std::span<const Event> events, ReplayConfig config);

}  // namespace matching_engine
