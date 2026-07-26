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

host_system=$(uname -s)
compiler_output=$("${CXX:-c++}" --version)
compiler_summary=${compiler_output%%$'\n'*}

run_tsan_command() {
  local status
  if run_command "$@"; then
    return 0
  else
    status=$?
  fi

  if [[ "$host_system" == "Darwin" &&
        "$compiler_summary" == Apple\ clang* ]]; then
    printf '%s\n' \
      "Apple Clang TSan could not complete on this macOS host: ${compiler_summary}" \
      'The failing command and its exact exit status are printed above.' \
      'This is not a skipped or passing TSan result.' \
      'Linux TSan concurrency/replay verification is required: bash scripts/run_linux.sh' \
      >&2
  fi
  return "$status"
}

run_command cmake --fresh -S . -B build/asan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON \
  -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF \
  -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=ON \
  -DMATCHING_ENGINE_ENABLE_TSAN=OFF
run_command cmake --build build/asan --parallel
run_command cmake -E env \
  ASAN_OPTIONS=halt_on_error=1 \
  UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/asan --output-on-failure \
  -LE 'allocation|benchmark_smoke'

run_tsan_command cmake --fresh -S . -B build/tsan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON \
  -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF \
  -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF \
  -DMATCHING_ENGINE_ENABLE_TSAN=ON
run_tsan_command cmake --build build/tsan --parallel
run_tsan_command cmake -E env TSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/tsan --output-on-failure \
  -L 'concurrency|replay' -LE 'allocation|benchmark_smoke'
