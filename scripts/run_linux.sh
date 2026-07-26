#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT_DIR"

DOCKER_DESKTOP_BIN=/Applications/Docker.app/Contents/Resources/bin
if [[ "$(uname -s)" == "Darwin" &&
      -x "$DOCKER_DESKTOP_BIN/docker-credential-desktop" ]]; then
  export PATH="$DOCKER_DESKTOP_BIN:$PATH"
fi

IMAGE=matching-engine-ubuntu:24.04
LINUX_BUILD_DIR="$ROOT_DIR/build/linux"
LINUX_REPORT_DIR="$ROOT_DIR/reports/linux"
mkdir -p "$LINUX_BUILD_DIR" "$LINUX_REPORT_DIR"

SOURCE_MOUNT="type=bind,src=$ROOT_DIR,dst=/workspace,readonly"
BUILD_MOUNT="type=bind,src=$LINUX_BUILD_DIR,dst=/workspace/build/linux"
REPORT_MOUNT="type=bind,src=$LINUX_REPORT_DIR,dst=/workspace/reports/linux"

declare -a commands=()
declare -a statuses=()
captured_output=

format_command() {
  local command_text
  printf -v command_text '%q ' "$@"
  printf '%s' "${command_text% }"
}

run_recorded() {
  local command_text
  local status
  command_text=$(format_command "$@")
  printf '+ %s\n' "$command_text"
  if "$@"; then
    status=0
  else
    status=$?
  fi
  printf 'exit status: %d\n' "$status"
  commands+=("$command_text")
  statuses+=("$status")
  if ((status != 0)); then
    printf '%s\n' \
      'Linux verification stopped at the failing command.' \
      'reports/linux/verification.md was not written or replaced.' >&2
    return "$status"
  fi
}

run_recorded_capture() {
  local command_text
  local status
  command_text=$(format_command "$@")
  printf '+ %s\n' "$command_text"
  if captured_output=$("$@" 2>&1); then
    status=0
  else
    status=$?
  fi
  printf '%s\n' "$captured_output"
  printf 'exit status: %d\n' "$status"
  commands+=("$command_text")
  statuses+=("$status")
  if ((status != 0)); then
    printf '%s\n' \
      'Linux verification stopped at the failing command.' \
      'reports/linux/verification.md was not written or replaced.' >&2
    return "$status"
  fi
}

run_linux_command() {
  local container_command=$1
  run_recorded docker run --rm \
    --mount "$SOURCE_MOUNT" \
    --mount "$BUILD_MOUNT" \
    --mount "$REPORT_MOUNT" \
    "$IMAGE" bash -c "$container_command"
}

run_linux_command_capture() {
  local container_command=$1
  run_recorded_capture docker run --rm \
    --mount "$SOURCE_MOUNT" \
    --mount "$BUILD_MOUNT" \
    --mount "$REPORT_MOUNT" \
    "$IMAGE" bash -c "$container_command"
}

run_recorded docker build --tag "$IMAGE" --file Dockerfile .

run_linux_command_capture 'clang++ --version'
compiler_output=$captured_output

run_linux_command 'cmake --fresh -S /workspace -B /workspace/build/linux/debug -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ -DBUILD_TESTING=ON -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF -DMATCHING_ENGINE_ENABLE_TSAN=OFF'
run_linux_command 'cmake --build /workspace/build/linux/debug --parallel'
run_linux_command_capture 'ctest --test-dir /workspace/build/linux/debug --output-on-failure'
debug_ctest_output=$captured_output

run_linux_command 'cmake --fresh -S /workspace -B /workspace/build/linux/asan -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ -DBUILD_TESTING=ON -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=ON -DMATCHING_ENGINE_ENABLE_TSAN=OFF'
run_linux_command 'cmake --build /workspace/build/linux/asan --parallel'
run_linux_command_capture 'ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --test-dir /workspace/build/linux/asan --output-on-failure -LE "allocation|benchmark_smoke"'
asan_ctest_output=$captured_output

run_linux_command 'cmake --fresh -S /workspace -B /workspace/build/linux/tsan -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ -DBUILD_TESTING=ON -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF -DMATCHING_ENGINE_ENABLE_TSAN=ON'
run_linux_command 'cmake --build /workspace/build/linux/tsan --parallel'
run_linux_command_capture 'TSAN_OPTIONS=halt_on_error=1 ctest --test-dir /workspace/build/linux/tsan --output-on-failure -L "concurrency|replay" -LE "allocation|benchmark_smoke"'
tsan_ctest_output=$captured_output

run_linux_command 'cmake --fresh -S /workspace -B /workspace/build/linux/release -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++ -DBUILD_TESTING=ON -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF -DMATCHING_ENGINE_ENABLE_TSAN=OFF'
run_linux_command 'cmake --build /workspace/build/linux/release --parallel'
run_linux_command_capture 'ctest --test-dir /workspace/build/linux/release --output-on-failure -L benchmark_smoke'
release_ctest_output=$captured_output

verification_date=$(date -u '+%Y-%m-%dT%H:%M:%SZ')
report_path="$LINUX_REPORT_DIR/verification.md"
temporary_report="$report_path.tmp"
{
  printf '# Linux Verification\n\n'
  printf -- '- Date (UTC): `%s`\n' "$verification_date"
  printf -- '- Image tag: `%s`\n' "$IMAGE"
  printf -- '- Base image: `ubuntu:24.04`\n'
  printf -- '- Workspace source mount: read-only\n'
  printf -- '- Writable mounts: `build/linux`, `reports/linux`\n\n'
  printf '## Compiler\n\n```text\n%s\n```\n\n' "$compiler_output"
  printf '## Results\n\n'
  printf '### Debug CTest\n\n```text\n%s\n```\n\n' "$debug_ctest_output"
  printf '### ASan/UBSan Supported CTest\n\n```text\n%s\n```\n\n' "$asan_ctest_output"
  printf '### TSan Replay/Concurrency CTest\n\n```text\n%s\n```\n\n' "$tsan_ctest_output"
  printf '### Release Benchmark Smoke CTest\n\n```text\n%s\n```\n\n' "$release_ctest_output"
  printf '## Commands and Exit Codes\n\n'
  for index in "${!commands[@]}"; do
    printf '```bash\n%s\n```\n\nExit code: `%s`\n\n' \
      "${commands[$index]}" "${statuses[$index]}"
  done
} >"$temporary_report"
mv "$temporary_report" "$report_path"
printf 'Wrote %s from successful Linux verification results.\n' "$report_path"
