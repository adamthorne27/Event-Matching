cmake_minimum_required(VERSION 3.20)
project(matching_engine VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MATCHING_ENGINE_BUILD_BENCHMARKS "Build matching-engine benchmarks" OFF)
option(MATCHING_ENGINE_ENABLE_ASAN_UBSAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MATCHING_ENGINE_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(MATCHING_ENGINE_ENABLE_ASAN_UBSAN AND MATCHING_ENGINE_ENABLE_TSAN)
  message(FATAL_ERROR "ASan/UBSan and TSan cannot be enabled together")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(MATCHING_ENGINE_ENABLE_ASAN_UBSAN)
  add_compile_options(-fsanitize=address,undefined)
  add_link_options(-fsanitize=address,undefined)
elseif(MATCHING_ENGINE_ENABLE_TSAN)
  add_compile_options(-fsanitize=thread)
  add_link_options(-fsanitize=thread)
endif()

include(CTest)
find_package(GTest 1.14 CONFIG REQUIRED)

add_library(
  matching_engine STATIC
  src/event.cpp
  src/order_book.cpp
  src/parser.cpp
  src/replay.cpp
  src/workload.cpp
  src/benchmark.cpp
  src/queue_benchmark.cpp
)
target_include_directories(matching_engine PUBLIC include)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(matching_engine PUBLIC atomic)
endif()
target_compile_definitions(
  matching_engine PRIVATE MATCHING_ENGINE_BUILD_TYPE="$<CONFIG>"
)
if(DEFINED MATCHING_ENGINE_SOURCE_VERSION)
  target_compile_definitions(
    matching_engine PRIVATE
    MATCHING_ENGINE_SOURCE_VERSION="${MATCHING_ENGINE_SOURCE_VERSION}"
  )
endif()

if(MATCHING_ENGINE_BUILD_BENCHMARKS)
  add_executable(
    matching_engine_bench benchmarks/matching_engine_bench.cpp
  )
  target_link_libraries(matching_engine_bench PRIVATE matching_engine)
endif()

if(MATCHING_ENGINE_BUILD_BENCHMARKS OR BUILD_TESTING)
  add_executable(queue_bench benchmarks/queue_bench.cpp)
  target_link_libraries(queue_bench PRIVATE matching_engine)
endif()

add_executable(event_test tests/event_test.cpp)
target_link_libraries(event_test PRIVATE matching_engine GTest::gtest_main)

add_executable(fixed_id_index_test tests/fixed_id_index_test.cpp)
target_link_libraries(fixed_id_index_test PRIVATE matching_engine GTest::gtest_main)

add_executable(order_book_matching_test tests/order_book_matching_test.cpp)
target_link_libraries(order_book_matching_test PRIVATE matching_engine GTest::gtest_main)

add_executable(order_book_lifecycle_test tests/order_book_lifecycle_test.cpp)
target_link_libraries(order_book_lifecycle_test PRIVATE matching_engine GTest::gtest_main)

add_executable(
  order_book_invariant_test
  tests/order_book_invariant_test.cpp
  tests/replay_artifact.cpp
)
target_link_libraries(order_book_invariant_test PRIVATE matching_engine GTest::gtest_main)

add_executable(matching_engine_replay tools/replay.cpp)
target_link_libraries(matching_engine_replay PRIVATE matching_engine)

add_executable(parser_test tests/parser_test.cpp)
target_link_libraries(parser_test PRIVATE matching_engine GTest::gtest_main)

add_executable(replay_test tests/replay_test.cpp)
target_link_libraries(replay_test PRIVATE matching_engine GTest::gtest_main)
add_dependencies(replay_test matching_engine_replay)
target_compile_definitions(
  replay_test PRIVATE
  MATCHING_ENGINE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  MATCHING_ENGINE_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
  MATCHING_ENGINE_REPLAY_PATH="${CMAKE_CURRENT_BINARY_DIR}/matching_engine_replay"
)

add_executable(
  workload_test
  tests/workload_test.cpp
  tests/replay_artifact.cpp
)
target_link_libraries(workload_test PRIVATE matching_engine GTest::gtest_main)
foreach(replay_artifact_target order_book_invariant_test workload_test)
  target_compile_definitions(
    ${replay_artifact_target} PRIVATE
    MATCHING_ENGINE_REPLAY_ARTIFACT_DIR="${CMAKE_CURRENT_BINARY_DIR}/replay_artifacts"
    MATCHING_ENGINE_REPLAY_PATH="$<TARGET_FILE:matching_engine_replay>"
    MATCHING_ENGINE_TEST_PATH="$<TARGET_FILE:${replay_artifact_target}>"
  )
  add_dependencies(${replay_artifact_target} matching_engine_replay)
endforeach()

add_executable(queue_unit_test tests/queue_unit_test.cpp)
target_link_libraries(queue_unit_test PRIVATE matching_engine GTest::gtest_main)

add_executable(queue_concurrency_test tests/queue_concurrency_test.cpp)
target_link_libraries(queue_concurrency_test PRIVATE matching_engine GTest::gtest_main)

if(NOT MATCHING_ENGINE_ENABLE_ASAN_UBSAN AND NOT MATCHING_ENGINE_ENABLE_TSAN)
  add_executable(allocation_test tests/allocation_test.cpp)
  target_link_libraries(
    allocation_test PRIVATE matching_engine GTest::gtest_main
  )
endif()

add_executable(benchmark_support_test tests/benchmark_support_test.cpp)
target_link_libraries(
  benchmark_support_test PRIVATE matching_engine GTest::gtest_main
)

add_executable(
  engine_benchmark_smoke_test tests/engine_benchmark_smoke_test.cpp
)
target_link_libraries(
  engine_benchmark_smoke_test PRIVATE matching_engine GTest::gtest_main
)

add_executable(
  queue_benchmark_smoke_test tests/queue_benchmark_smoke_test.cpp
)
target_link_libraries(
  queue_benchmark_smoke_test PRIVATE matching_engine GTest::gtest_main
)
target_compile_definitions(
  queue_benchmark_smoke_test PRIVATE
  MATCHING_ENGINE_QUEUE_BENCH_PATH="${CMAKE_CURRENT_BINARY_DIR}/queue_bench"
)
if(TARGET queue_bench)
  add_dependencies(queue_benchmark_smoke_test queue_bench)
endif()

add_executable(
  queue_benchmark_runner_test tests/queue_benchmark_runner_test.cpp
)
target_link_libraries(
  queue_benchmark_runner_test PRIVATE matching_engine GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(event_test PROPERTIES LABELS unit)
gtest_discover_tests(fixed_id_index_test PROPERTIES LABELS unit)
gtest_discover_tests(order_book_matching_test PROPERTIES LABELS unit)
gtest_discover_tests(order_book_lifecycle_test PROPERTIES LABELS unit)
gtest_discover_tests(order_book_invariant_test PROPERTIES LABELS invariant)
gtest_discover_tests(parser_test PROPERTIES LABELS replay)
gtest_discover_tests(replay_test PROPERTIES LABELS replay)
gtest_discover_tests(workload_test PROPERTIES LABELS unit)
gtest_discover_tests(queue_unit_test PROPERTIES LABELS unit)
add_test(
  NAME QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract
  COMMAND queue_unit_test
          --gtest_filter=QueueUnitTest.AllVariantsHaveSameBoundedWraparoundContract
)
add_test(
  NAME QueueUnitConcurrency.AllVariantsRejectInvalidCapacities
  COMMAND queue_unit_test
          --gtest_filter=QueueUnitTest.AllVariantsRejectInvalidCapacities
)
add_test(
  NAME QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata
  COMMAND queue_unit_test
          --gtest_filter=QueueUnitTest.ReportsRuntimeLockFreeMetadata
)
set_tests_properties(
  QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract
  QueueUnitConcurrency.AllVariantsRejectInvalidCapacities
  QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata
  PROPERTIES LABELS concurrency TIMEOUT 30
)
gtest_discover_tests(
  queue_concurrency_test PROPERTIES LABELS concurrency TIMEOUT 30
)
if(NOT MATCHING_ENGINE_ENABLE_ASAN_UBSAN AND NOT MATCHING_ENGINE_ENABLE_TSAN)
  gtest_discover_tests(allocation_test PROPERTIES LABELS allocation)
endif()
gtest_discover_tests(benchmark_support_test PROPERTIES LABELS unit)
gtest_discover_tests(
  engine_benchmark_smoke_test PROPERTIES LABELS benchmark_smoke TIMEOUT 30
)
gtest_discover_tests(
  queue_benchmark_smoke_test PROPERTIES LABELS benchmark_smoke TIMEOUT 60
)
gtest_discover_tests(
  queue_benchmark_runner_test PROPERTIES LABELS benchmark_smoke TIMEOUT 60
)
