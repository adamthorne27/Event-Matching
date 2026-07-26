# Benchmark Report: matching_engine_spsc

Format version: 1

Latency definition: `immediately before each successful SPSC enqueue attempt through immediately after ReplayEngine::process; failed-attempt timestamps are discarded; every measured message is sampled`

## Options

| Field | Value |
|---|---:|
| Seed | 42 |
| Messages | 10000000 |
| Warmup | 1000000 |
| Repetitions | 5 |
| Queue capacity | 64 |
| MPSC producers | 4 |
| Report prefix | reports/native/headline |
| Require targets | true |

## Environment

| Field | Value |
|---|---|
| OS | Darwin 25.0.0 |
| Architecture | arm64 |
| CPU | Apple M1 Max |
| Compiler | Apple Clang 17.0.0 (clang-1700.6.4.2) |
| Build type | Release |
| Source version | unversioned |

## Runs

| Run | Processed | Accepted | Rejected | Quotes | Orders | Trade messages | Match trades | Push attempts | Full responses | Consumed | Elapsed (ns) | Messages/second | Samples | P50 (ns) | P95 (ns) | P99 (ns) | Reconciled | Invariants OK |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 10000000 | 10000000 | 0 | 4000114 | 4664572 | 1335314 | 651751 | 63707163 | 53707163 | 10000000 | 1915166625 | 5221477.792 | 10000000 | 8500 | 20916 | 23292 | true | true |
| 2 | 10000000 | 10000000 | 0 | 4000114 | 4664572 | 1335314 | 651751 | 63606278 | 53606278 | 10000000 | 1808443958 | 5529615.643 | 10000000 | 8417 | 20625 | 22042 | true | true |
| 3 | 10000000 | 10000000 | 0 | 4000114 | 4664572 | 1335314 | 651751 | 62857831 | 52857831 | 10000000 | 1754410709 | 5699919.608 | 10000000 | 8333 | 20583 | 21917 | true | true |
| 4 | 10000000 | 10000000 | 0 | 4000114 | 4664572 | 1335314 | 651751 | 65206928 | 55206928 | 10000000 | 1900857917 | 5260782.466 | 10000000 | 8625 | 20750 | 23334 | true | true |
| 5 | 10000000 | 10000000 | 0 | 4000114 | 4664572 | 1335314 | 651751 | 63311966 | 53311966 | 10000000 | 1724693167 | 5798132.788 | 10000000 | 8333 | 20417 | 21958 | true | true |

## Aggregate

| Metric | Value |
|---|---:|
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 20000570 |
| Orders | 23322860 |
| Trade messages | 6676570 |
| Match trades | 3258755 |
| Push attempts | 318690166 |
| Full responses | 268690166 |
| Consumed | 50000000 |
| Elapsed (ns) | 9103572376 |
| Messages/second | 5492349.370 |
| Latency samples | 50000000 |
| P50 latency (ns) | 8417 |
| P95 latency (ns) | 20667 |
| P99 latency (ns) | 22292 |

## Status

| Check | Value |
|---|---:|
| Lock-free | true |
| Reconciled | true |
| Invariants OK | true |
| Throughput target (messages/second) | >= 4200000 |
| P99 latency target (ns) | < 35000 |
| Throughput target met | true |
| Latency target met | true |
| Combined pass | true |
