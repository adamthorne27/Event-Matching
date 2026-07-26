# Matching Engine

## Scope

This repository contains a C++20, in-memory replay and order-matching engine.
Version 1 supports one symbol and one matching consumer. Producers hand events
to that consumer through fixed-capacity queues.

## Architecture

Input records are parsed into normalized events and processed by a deterministic
`ReplayEngine`. Its `OrderBook` applies price-time priority with maker-price
trades. Bid and ask books use dense price-level arrays, live orders come from a
preallocated node pool, and a fixed open-addressed ID index locates orders.

Concurrency stops at the queue boundary. The repository provides bounded SPSC
and MPSC queues with acquire/release and sequentially consistent variants, plus
bounded mutex baselines. Replay counters, reports, and final state digests are
deterministic for the same configuration and input.

```text
fixture records -> parser -> normalized events ----\
                                                     -> bounded SPSC/MPSC queue
generated workload -> events ----------------------/   -> single-consumer ReplayEngine
                                                         -> OrderBook
                                                         -> trades/counters/digest
                                                         -> reports
```

## Repository layout

| Path | Purpose |
|---|---|
| [`CMakeLists.txt`](CMakeLists.txt) | C++20 targets, test registration, and build options |
| [`include/matching_engine/`](include/matching_engine/) | Public engine, replay, queue, and benchmark interfaces |
| [`src/`](src/) | Matching, parsing, replay, workload, and reporting implementations |
| [`tests/`](tests/) | Unit, invariant, replay, concurrency, allocation, and benchmark-smoke tests |
| [`fixtures/replay_v1.csv`](fixtures/replay_v1.csv) | Versioned deterministic replay fixture |
| [`tools/replay.cpp`](tools/replay.cpp) | Fixture replay command-line tool |
| [`benchmarks/`](benchmarks/) | Engine and queue benchmark executables |
| [`scripts/`](scripts/) | Native, sanitizer, Linux, and benchmark workflows |
| [`reports/`](reports/) | Checked-in verification and benchmark evidence |

## Prerequisites

- CMake 3.20 or newer
- A C++20 compiler
- A CMake-discoverable GTest 1.14 package
- Bash
- Docker with a running daemon for the Ubuntu workflow

Run the following commands from the repository root.

## Build and test

```bash
bash scripts/run_native_tests.sh
```

This freshly configures `build/debug`, builds the library, replay tool, queue
benchmark support, and test executables, then runs the complete CTest suite.
The primary CMake targets are `matching_engine`, `matching_engine_replay`,
`matching_engine_bench` when benchmarks are enabled, and `queue_bench` when
benchmarks or tests are enabled.

## Replay a deterministic fixture

After the native Debug build:

```bash
./build/debug/matching_engine_replay \
  --input fixtures/replay_v1.csv \
  --report build/debug/matching_engine_replay.txt
```

The fixture covers every supported record shape and one malformed record.
Malformed records are normalized and reported as rejected events without
mutating the book.

## Run sanitizers

```bash
bash scripts/run_sanitizers.sh
```

The script uses separate Debug builds for ASan/UBSan and TSan. It excludes the
allocation override and benchmark-smoke tests from sanitizer selections.

For the recorded Ubuntu 24.04 workflow:

```bash
bash scripts/run_linux.sh
```

The Docker workflow runs Debug, ASan/UBSan, TSan, and Release benchmark-smoke
stages with a read-only source mount.

## Run benchmarks

Run the scripts in this order:

```bash
bash scripts/run_headline_benchmark.sh
bash scripts/run_queue_benchmark.sh
```

The first script configures a Release build with benchmarks enabled and runs
the end-to-end SPSC-to-engine workload. The second reuses that build for the
six-variant queue comparison.

## Verified evidence

The [Ubuntu verification record](reports/linux/verification.md), captured on
Ubuntu 24.04 aarch64 with Clang 18.1.3, reports 93/93 Debug tests, 88/88
ASan/UBSan tests, 24/24 TSan replay/concurrency tests, and 4/4 Release
benchmark-smoke tests passing.

The current [native engine report](reports/native/headline.md) records an Apple
M1 Max, Darwin 25.0.0 arm64, Apple Clang 17.0.0 Release run. Across five
repetitions of 10,000,000 measured messages after 1,000,000 warmup messages
with seed 42 and SPSC capacity 64, it reports 5,492,349.370 messages/second,
22,292 ns aggregate p99 latency, and 50,000,000 latency samples.

The current [native queue report](reports/native/queue-comparison.md) uses the
same machine and compiler. Each variant ran five repetitions of 10,000,000
measured 64-byte payloads after 1,000,000 warmup payloads, with capacity 1,024;
SPSC used one producer and MPSC used four.

| Variant | Messages/second | P99 latency |
|---|---:|---:|
| `spsc_acquire_release` | 8,425,654.931 | 34,625 ns |
| `spsc_seq_cst` | 4,638,567.910 | 113,375 ns |
| `mutex_spsc` | 5,931,156.063 | 114,333 ns |
| `mpsc_acquire_release` | 4,759,004.432 | 56,167 ns |
| `mpsc_seq_cst` | 4,243,166.179 | 44,417 ns |
| `mutex_mpsc` | 2,079,712.615 | 881,750 ns |

These benchmark values are observations for the named machine and workloads,
not cross-machine performance claims. The native reports record
`source_version` as `unversioned`.

## Design decisions

[`DESIGN.md`](DESIGN.md) is the detailed contract for event semantics, order
lifecycle, replay sequencing, queue memory ordering, invariants, allocation
boundaries, and benchmark methodology. The central tradeoff is boundedness:
fixed capacities and one matching writer make allocation, backpressure, and
replay behavior explicit at the cost of dynamic growth and multi-symbol
parallelism.

## Limitations

- State is in memory and bounded by fixed price, order, trade-buffer, and queue
  capacities.
- Version 1 has one symbol and one matching consumer.
- Networking, exchange protocols, persistence, recovery, multi-symbol and
  distributed matching are outside the current scope.
- Auctions, iceberg orders, stop orders, and self-trade prevention are not
  implemented.
- The project makes no production-readiness or universal-performance claim.
# Event-Matching
