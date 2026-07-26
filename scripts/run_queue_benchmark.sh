#!/usr/bin/env bash
set -euo pipefail
cmake --build build/release --parallel
./build/release/queue_bench \
  --seed 42 --messages 10000000 --warmup 1000000 --repetitions 5 \
  --queue-capacity 1024 --mpsc-producers 4 \
  --report-prefix reports/native/queue-comparison
