#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT_DIR"

run_command() {
  local command_text
  local status
  printf -v command_text '%q ' "$@"
  command_text=${command_text% }
  printf '+ %s\n' "$command_text"
  if "$@"; then
    status=0
  else
    status=$?
  fi
  printf 'exit status: %d\n' "$status"
  return "$status"
}

run_command cmake --fresh -S . -B build/debug \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON \
  -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF \
  -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF \
  -DMATCHING_ENGINE_ENABLE_TSAN=OFF
run_command cmake --build build/debug --parallel
run_command ctest --test-dir build/debug --output-on-failure
