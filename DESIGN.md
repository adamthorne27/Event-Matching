# Matching Engine Design

## Purpose and Scope

This project is a C++20, in-memory, single-symbol replay and matching engine.
It has one writer to the order book; producer concurrency ends at a bounded
queue consumed by that writer. Prices are signed integer ticks and quantities
are unsigned integers.

The components are deliberately narrow: `Event` and `parse_line` normalize
input; `OrderBook` owns matching state; `ReplayEngine` owns sequencing, quotes,
counters, and digests; the three ring types own handoff; `generate_workload`
creates traffic; and the benchmark layers measure and report it.

## Event Contract

The public scalar types are `Sequence`, `OrderId`, `Price`, and `Quantity`.
`EventType` has `Quote`, `Add`, `Cancel`, `Modify`, `Execute`, `Gap`, and
`Malformed`. `MessageClass` has `Quote`, `Order`, `Trade`, and `Control`.

The fixed-size `Event` contains `sequence`, `order_id`, `auxiliary`, `price`,
`quantity`, `type`, `message_class`, `side`, and `reserved`, in that declaration
order. Its factories are the public construction API:

Construction uses the public factories declared in `event.h`:

```cpp
static Event quote(Sequence, Side, Price, Quantity) noexcept;
static Event add(Sequence, OrderId, Side, Price, Quantity) noexcept;
static Event cancel(Sequence, OrderId) noexcept;  static Event modify(Sequence, OrderId, Price, Quantity) noexcept;
static Event execute(Sequence, OrderId, Quantity) noexcept;
static Event gap(Sequence expected, Sequence observed) noexcept;  static Event malformed(std::uint64_t input_hash) noexcept;
```

`Gap` stores expected in `sequence` and observed in `auxiliary`; `Malformed`
stores its stable input hash in `auxiliary`. `Execute` is a
`MessageClass::Trade`; add, cancel, and modify are orders.

The parser accepts exactly these comma-separated records:

```text
Q,sequence,side,price,quantity
A,sequence,order_id,side,price,quantity
C,sequence,order_id
M,sequence,order_id,price,quantity
E,sequence,order_id,quantity
G,expected_sequence,observed_sequence
```

Sides are `B` or `S`. Integer parsing must consume each complete field.
`parse_stream` skips lines whose first byte is `#`; other invalid lines,
including blank lines, normalize to `Malformed`. Their FNV-1a hash includes
the input bytes followed by the one-based line number.

## Order Book API and Data Layout

`OrderBook` exposes the API declared in `order_book.h`:

```cpp
explicit OrderBook(BookConfig config);
ApplyOutcome apply(const Event&, TradeBuffer* trades = nullptr) noexcept;
std::optional<OrderView> find_order(OrderId) const noexcept;
std::optional<Price> best_bid() const noexcept;  std::optional<Price> best_ask() const noexcept;
std::size_t live_orders() const noexcept;  std::uint64_t canonical_digest() const noexcept;
InvariantResult check_invariants() const;  BookStats stats() const noexcept;
```

`BookConfig` fixes `min_price`, `max_price`, and `max_orders`. Construction
allocates bid and ask `PriceLevel` vectors for the inclusive tick range, an
`OrderNode` pool, and a free-slot stack. Levels store head/tail indices, total
quantity, and count; nodes store ID, side, price, quantity, priority, 32-bit
previous/next indices, and activity. Best prices are cached level indices and
empty-best removal scans the contiguous price array.

`detail::FixedIdIndex` is a fixed-entry open-addressed `OrderId`-to-node map.
Its power-of-two table has at most 50% configured occupancy. `erase` closes a
probe-chain hole with backward-shift deletion; there are no tombstones.

## Order Lifecycle and Matching

`OrderBook::apply` accepts only add, cancel, modify, and execute events. It
returns an `ApplyOutcome` containing `ApplyCode`, executed quantity, trade
count, and remaining quantity. Validation failures return before mutation.

An add requires a unique ID, real side, in-range price, positive quantity, and
one free node. A full book rejects even an aggressive add before matching. A
valid add crosses the head of each best opposite level while its limit permits;
this gives better-price then FIFO priority and resting-price trades. Partial
makers retain priority, full makers are freed, and an incoming remainder gets
the next priority token at its level tail. Cancel requires a live ID and frees
its unlinked, de-indexed node.

Modify validates the live ID, replacement price, and positive quantity. At the
same price, equality is a no-op and reduction retains priority. An increase or
price change reuses the node as an aggressive replacement with the original ID
and side; a resting remainder loses priority, even when the pool is full.

Execute externally reduces one live order by a positive quantity no greater
than its remainder. Partial execution retains priority and full execution
removes the order. It emits no `Trade`, so `trade_count` is zero. Optional
capture uses caller-owned `TradeBuffer`; overflow affects capture, not matching
or the total trade count.

## Book Invariants

`OrderBook::check_invariants` is an out-of-band diagnostic, not a hot-loop
check. It verifies:

- pool, free-stack, price-level, and configured capacities agree;
- every node is exactly one of active or free;
- active IDs are unique, indexed to the same node, and counts reconcile;
- active side, price, quantity, priority, and reachability are valid;
- list endpoints, links, ownership, count, quantity, and FIFO priority agree;
- cached best prices identify the correct levels; and
- the resting book is uncrossed: `best_bid < best_ask` when both exist.

`canonical_digest` traverses bids from high to low and asks from low to high,
hashing normalized node fields in FIFO order rather than object bytes.

## Replay Semantics

`ReplayEngine` exposes the API declared in `replay.h`:

```cpp
explicit ReplayEngine(ReplayConfig config);
ProcessOutcome process(const Event&, TradeBuffer* trades = nullptr) noexcept;
const OrderBook& book() const noexcept;
const ReplayCounters& counters() const noexcept;
std::uint64_t final_digest() const noexcept;
```

Every call increments `processed` and one class counter, with
`accepted + rejected == processed`. `ReplayCounters::trades` counts external
`Execute` messages; `executions` counts maker/taker trades from add or modify.

A regular `event.sequence` must equal the expected value. Mismatch returns
`SequenceMismatch` without mutation or advance. Once it matches, expected
advances even when quote validation or `OrderBook::apply` rejects the event.
A valid quote has a real side, in-range price, and positive quantity; it only
replaces that side's replay quote state.

Malformed input returns `Malformed` without book mutation or sequence advance.
A gap requires expected to equal replay state and observed not less than it;
it leaves the book unchanged and sets expected to `observed + 1`.

Replay hashing starts with a format tag and `ReplayConfig`, then includes event
fields, `ApplyOutcome`, expected values, captured trades, and overflow.
`final_digest` adds expected, counters, quote states, and the canonical book.
Defined byte-wise integer encoding excludes addresses, padding, and wall time.
`replay_events` emits normalized text, digests, and the final invariant result.

## Queues, Memory Ordering, and Backpressure

All queues require a power-of-two capacity of at least two and expose
`try_push`, `try_pop`, `capacity`, and `lock_free`. Full/empty return `false`;
unread data is not overwritten and capacity is never waited on internally.

`SpscRing<T, Mode>` puts producer `head_` and consumer `tail_` on separate cache
lines. Acquire/release mode loads the owned index relaxed, observes its peer
with acquire, accesses the element, and publishes with release.
`MpscRing<T, Mode>` uses per-cell sequence generations: producers reserve via
relaxed `enqueue_` CAS and release-publish; the single consumer acquire-loads,
reads, then release-marks the next generation. Its `dequeue_` is consumer-owned.

`SequentiallyConsistent` maps the same roles to `seq_cst`. `lock_free()` checks
the actual atomics at runtime. `MutexRing<T>` uses one mutex and reports false.

Producers busy-retry after a full response. Each measured retry gets a fresh
timestamp; failed-attempt timestamps are discarded. Evidence must satisfy
`push_attempts == accepted + full_responses`, `accepted == consumed`, one
latency sample per consumed item, exact-once delivery, and per-producer order.

## Allocation Boundary and Workload Generation

Book state, replay trades, queue cells, events, and latency storage are
allocated before measured steady state. The allocation test starts global
counting only after constructing the workload, `ReplayEngine`, SPSC queue,
trade buffer, and latency vector; replay plus queue push/pop then allocates zero
heap blocks.

`generate_workload(WorkloadConfig)` uses seeded `std::mt19937_64` and a serial
`GeneratorBook`. Defaults are 40% quote, 25% add, 10% cancel, 10% modify, 15%
execute, 20% aggressive adds, and quantities `[1, 100]`. The model chooses live
IDs, changes invalid empty-book actions to adds, changes at-capacity adds to
executes, and mirrors matching. Headline traffic is contiguous and valid;
negative events remain in parser, replay, and correctness fixtures.

Invariant and seeded-workload tests persist each valid generated stream under
the active build tree's `replay_artifacts/` directory before applying it. The
test-only writer emits the supported `Q/A/C/M/E/G` shapes, reparses the file and
requires exact event equality, and rejects a normalized malformed event because
its original input bytes are unavailable. Each processing failure is scoped
with the seed, event index, absolute artifact path, and an exact gtest command
that reruns the original deterministic test and its original `BookConfig`. A
separate CLI inspection command replays the bytes with the replay executable's
fixed default configuration; it is a parser/report smoke path, not an exact
behavioral rerun. These generated diagnostics are build artifacts, not
checked-in benchmark evidence.

## Benchmark and Report Contract

`matching_engine_bench` measures an acquire/release SPSC feeding one
`ReplayEngine`. Workload generation and storage construction occur before
timing. The producer and consumer finish the warmup prefix, meet at a barrier,
and then process the measured suffix. Throughput spans barrier completion to
the timestamp immediately after the last `ReplayEngine::process`.

Engine latency starts immediately before each successful enqueue attempt and
ends immediately after `ReplayEngine::process`. Every measured message has one
sample. The headline run also requires nonzero quote, order, external trade,
and matching-trade counts, zero rejected/control messages, counter
reconciliation, final book invariants, and runtime SPSC lock-free status.

`LatencyHistogram` stores exact `(latency_ns, count)` buckets. Report
validation sorts and merges duplicate buckets, rejects zero-count or
count-mismatched histograms and counter overflows, and computes p50/p95/p99 by
nearest rank over the aggregate of all repetitions. It also derives rather
than trusts reconciliation and invariant status fields.

The exact engine targets are aggregate throughput `>= 4,200,000` messages per
second and aggregate p99 latency `< 35,000` ns. `combined_pass` additionally
requires lock-free status, reconciliation, and invariants. `--require-targets`
makes a target miss exit with status 4; without it, measured misses are still
written truthfully. Invalid evidence exits 3, while option/report I/O errors
exit 2.

Shared CLI validation rejects unknown or missing options, zero messages or
repetitions, a queue capacity below two or not a power of two, and zero MPSC
producers. The engine also rejects `warmup + messages` overflow. Reports record
the options, environment, source version, per-run raw metrics, aggregate
metrics, exact JSON histograms, percentiles, targets, and derived status. JSON
and Markdown are written through temporary files followed by rename; invalid
reports are not emitted.

Queue comparison support is separate in `queue_benchmark.h`,
`queue_benchmark.cpp`, and `queue_bench`. It uses a fixed 64-byte
`QueuePayload` and runs six variants: `spsc_acquire_release`, `spsc_seq_cst`,
`mutex_spsc`, `mpsc_acquire_release`, `mpsc_seq_cst`, and `mutex_mpsc`.
All receive the same seed, payload count, warmup, repetitions, and capacity;
MPSC and its mutex baseline share the configured producer count. Queue latency
ends immediately after pop and does not include engine application.
`queue_bench` rejects `--require-targets` because queue comparisons have no
headline thresholds; it emits its own JSON and Markdown only after all six
variants pass report, exact-once, order, and reconciliation validation.

`matching_engine_replay` accepts exactly `--input <fixture> --report <path>`.
It returns 2 for usage errors, 1 for input/report I/O failure, and 3 for a final
book invariant failure. Malformed records are expected replay rejections and
do not by themselves make the CLI fail.

## Sanitizer and Platform Boundaries

CMake sanitizer modes are mutually exclusive. ASan/UBSan covers bounds,
lifetime, and undefined behavior; TSan is run only for concurrency and replay
labels. Allocation and benchmark-smoke tests are excluded from the provided
sanitizer workflows. Those workflows use separate Debug trees, and the
checked-in Release benchmark measurements were not sanitizer measurements.

`scripts/run_sanitizers.sh` reports an Apple Clang TSan failure as a failure,
not a skip or pass. `scripts/run_linux.sh` uses an Ubuntu 24.04-tagged image
(not digest-pinned), Clang, read-only source mounting, and separate writable
build/report mounts.
It writes `reports/linux/verification.md` only after every recorded Linux
command succeeds. Platform evidence is local to the recorded environment.

## Limitations and Non-Goals

The engine is bounded, in memory, single-symbol, and single-writer. Levels and
queues do not grow, and producers busy-spin under backpressure. There is no
networking, exchange protocol, persistence, recovery, auction, iceberg/stop
order, self-trade prevention, or fee model. Quotes are replay metadata and
external executes do not synthesize `Trade`s. The headline covers only
acquire/release SPSC handoff; lock-free and performance evidence is local to
the machine. Sequence and priority wraparound have no special protocol. This
is a correctness and measurement project, not a production venue.
