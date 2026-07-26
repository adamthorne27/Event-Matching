#!/usr/bin/env bash
set -euo pipefail
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DMATCHING_ENGINE_BUILD_BENCHMARKS=ON
cmake --build build/release --parallel
./build/release/matching_engine_bench \
  --seed 42 --messages 10000000 --warmup 1000000 --repetitions 5 \
  --queue-capacity 64 --report-prefix reports/native/headline --require-targets
