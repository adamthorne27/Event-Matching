# Evidence Index

This directory contains the retained benchmark and platform-verification
evidence for the matching engine. See the [project overview](../README.md) for
build and usage instructions and the [design contract](../DESIGN.md) for the
implementation and measurement methodology.

## Retained evidence

| Evidence set | Machine-readable source | Readable rendering | Regeneration workflow |
|---|---|---|---|
| Native engine headline | [JSON](native/headline.json) | [Markdown](native/headline.md) | [`run_headline_benchmark.sh`](../scripts/run_headline_benchmark.sh) |
| Native queue comparison | [JSON](native/queue-comparison.json) | [Markdown](native/queue-comparison.md) | [`run_queue_benchmark.sh`](../scripts/run_queue_benchmark.sh) |
| Linux verification | — | [Captured verification record](linux/verification.md) | [`run_linux.sh`](../scripts/run_linux.sh) |

For each native benchmark, JSON is the machine-readable source evidence. Its
paired Markdown file is a readable rendering of the same run. The JSON retains
the environment, workload options, per-run measurements, exact latency
histograms, aggregate metrics, and derived status fields.

Run the regeneration workflows from the repository root. The queue workflow
reuses the Release build configured by the headline workflow, so run the
headline workflow first when starting from a clean workspace. The Linux
workflow uses Docker and replaces its verification record only after all
recorded stages succeed.

## Measurement boundaries

The engine headline measures an acquire/release SPSC feeding one
`ReplayEngine`. Its latency begins immediately before each successful enqueue
attempt and ends immediately after `ReplayEngine::process`, so it includes the
queue handoff and engine application.

The queue comparison measures the six bounded queue variants independently of
the engine. Its latency begins before a successful push and ends immediately
after pop. It does not include matching-engine application. Engine and queue
latency percentiles therefore have different endpoints and are not directly
comparable.

Queue variants share payload size, capacity, warmup, measured count,
repetitions, and seed. Atomic and mutex results are comparable within the same
SPSC or MPSC topology; SPSC and MPSC use different producer counts and should
not be treated as a universal ranking.

## Provenance and interpretation

- Native reports name the hardware, operating system, compiler, build type,
  workload, and raw repetitions used for the recorded observations.
- Both native reports record `source_version` as `unversioned`, so those
  measurements are not tied to a repository commit.
- The Linux record captures its date, container image, compiler, executed
  commands, command output, and exit codes.
- Performance results are machine- and workload-specific observations.
  Hardware, compiler, operating system, contention, and scheduling can change
  throughput and latency.
- Release performance evidence and sanitizer verification are separate
  workflows. Verification timings are not included in the benchmark reports.
- These records support reproducibility and inspection; they are not
  production-readiness or universal-performance claims.
