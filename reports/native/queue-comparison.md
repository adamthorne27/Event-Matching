# Queue Comparison Benchmark

Format version: 1

Latency definition: immediately before each successful queue enqueue attempt through immediately after queue pop; failed-attempt timestamps are discarded; every measured payload is sampled

## Environment

| Field | Value |
|---|---|
| OS | Darwin 25.0.0 |
| Architecture | arm64 |
| CPU | Apple M1 Max |
| Compiler | Apple Clang 17.0.0 (clang-1700.6.4.2) |
| Build type | Release |
| Source version | unversioned |

## Options

| Field | Value |
|---|---:|
| Seed | 42 |
| Messages | 10000000 |
| Warmup | 1000000 |
| Repetitions | 5 |
| Queue capacity | 1024 |
| MPSC producers | 4 |
| Payload size (bytes) | 64 |

## Methodology

Each variant receives the same root seed, measured payload count, warmup count, repetition count, and queue capacity. SPSC variants use one producer; MPSC variants use the configured producer count. Full responses record queue backpressure. Failed-attempt latency timestamps are discarded, and every measured payload contributes one latency sample.

## Variant: spsc_acquire_release

| Field | Value |
|---|---:|
| Topology | spsc |
| Memory order | acquire_release |
| Producer count | 1 |
| Child seeds | 13679457532755275413 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 50233458 |
| Full responses (backpressure) | 233458 |
| Consumed | 50000000 |
| Elapsed (ns) | 5934256792 |
| Latency samples | 50000000 |
| Messages/second | 8425654.931 |
| P50 latency (ns) | 1000 |
| P95 latency (ns) | 7875 |
| P99 latency (ns) | 34625 |
| Lock-free | true |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

## Variant: spsc_seq_cst

| Field | Value |
|---|---:|
| Topology | spsc |
| Memory order | seq_cst |
| Producer count | 1 |
| Child seeds | 13679457532755275413 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 51228116 |
| Full responses (backpressure) | 1228116 |
| Consumed | 50000000 |
| Elapsed (ns) | 10779188958 |
| Latency samples | 50000000 |
| Messages/second | 4638567.910 |
| P50 latency (ns) | 583 |
| P95 latency (ns) | 33000 |
| P99 latency (ns) | 113375 |
| Lock-free | true |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

## Variant: mutex_spsc

| Field | Value |
|---|---:|
| Topology | spsc |
| Memory order | mutex |
| Producer count | 1 |
| Child seeds | 13679457532755275413 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 52833959 |
| Full responses (backpressure) | 2833959 |
| Consumed | 50000000 |
| Elapsed (ns) | 8430059750 |
| Latency samples | 50000000 |
| Messages/second | 5931156.063 |
| P50 latency (ns) | 6000 |
| P95 latency (ns) | 68417 |
| P99 latency (ns) | 114333 |
| Lock-free | false |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

## Variant: mpsc_acquire_release

| Field | Value |
|---|---:|
| Topology | mpsc |
| Memory order | acquire_release |
| Producer count | 4 |
| Child seeds | 13679457532755275413, 13432527470776545160, 18105923034897077331, 17864077645780634326 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 52838492 |
| Full responses (backpressure) | 2838492 |
| Consumed | 50000000 |
| Elapsed (ns) | 10506399125 |
| Latency samples | 50000000 |
| Messages/second | 4759004.432 |
| P50 latency (ns) | 1083 |
| P95 latency (ns) | 5000 |
| P99 latency (ns) | 56167 |
| Lock-free | true |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

## Variant: mpsc_seq_cst

| Field | Value |
|---|---:|
| Topology | mpsc |
| Memory order | seq_cst |
| Producer count | 4 |
| Child seeds | 13679457532755275413, 13432527470776545160, 18105923034897077331, 17864077645780634326 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 57283454 |
| Full responses (backpressure) | 7283454 |
| Consumed | 50000000 |
| Elapsed (ns) | 11783653500 |
| Latency samples | 50000000 |
| Messages/second | 4243166.179 |
| P50 latency (ns) | 875 |
| P95 latency (ns) | 4792 |
| P99 latency (ns) | 44417 |
| Lock-free | true |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

## Variant: mutex_mpsc

| Field | Value |
|---|---:|
| Topology | mpsc |
| Memory order | mutex |
| Producer count | 4 |
| Child seeds | 13679457532755275413, 13432527470776545160, 18105923034897077331, 17864077645780634326 |
| Processed | 50000000 |
| Accepted | 50000000 |
| Rejected | 0 |
| Quotes | 0 |
| Orders | 0 |
| Trade messages | 0 |
| Match trades | 0 |
| Push attempts | 218544397 |
| Full responses (backpressure) | 168544397 |
| Consumed | 50000000 |
| Elapsed (ns) | 24041783292 |
| Latency samples | 50000000 |
| Messages/second | 2079712.615 |
| P50 latency (ns) | 467334 |
| P95 latency (ns) | 748292 |
| P99 latency (ns) | 881750 |
| Lock-free | false |
| Attempts reconcile | true |
| Delivery reconciles | true |
| Exact once | true |
| Per-producer order | true |
| Reconciled | true |
| Invariants OK | true |

