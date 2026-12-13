# Sanitizer verification

## Scope

Milestone 8.5 checked the classical Debug build at `b7d7013` on x86-64 Linux 6.8.0-149-generic with glibc 2.35. The presets instrument project C++ targets. All games and dataset writes in these checks run locally.

## Rules, search and persistence

Run from the repository root in Bash. Configure each build directory with the indicated compiler on its first use. CMake can fetch its pinned dependencies or reuse a local source cache.

```sh
CXX=clang++-21 cmake --preset asan -B build/289/asan-clang \
  -DCMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE=PRE_TEST
cmake --build build/289/asan-clang --target core_tests --parallel 5
export ASAN_OPTIONS="detect_leaks=1:halt_on_error=1:log_path=$PWD/build/289/asan-report"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1:log_path=$PWD/build/289/ubsan-report"
ctest --test-dir build/289/asan-clang --output-on-failure --no-tests=error \
  -R '^(ReferenceEngineTest|CapturesTest|AlphaBetaTest|MctsCorrectnessTest|TrainingDatasetTest|ReplayBufferTest)\.'
```

All 38 tests passed under Clang 21.1.8 with ASan, leak detection and UBSan. They cover reference-engine agreement, captures, alpha-beta and MCTS search, interrupted dataset writes, corrupt shards and replay-buffer persistence.

## Offline command-line tools

Clang 21 encountered an ambiguous `dotenv` reference while compiling the bundled `cpp-dotenv` dependency for the CLI tools. Use GCC 11.4 in a separate ASan/UBSan build for these checks. Keep the sanitizer environment variables from the preceding section so diagnostics survive the dataset fixture’s stderr redirection.

```sh
CXX=g++-11 cmake --preset asan
cmake --build --preset asan --target tournament generate-dataset --parallel 8
ctest --preset asan --output-on-failure \
  -R '^(GenerateDatasetCli\.GeneratesAndResumesOffline|TournamentCli\.OfflineMatch)$'
```

Both tests passed. The dataset fixture generated and resumed a seeded dataset, and the tournament fixture completed four games with two workers. Neither ASan nor UBSan wrote a diagnostic report.

## Parallel scheduling and shared state

```sh
CXX=clang++-21 cmake --preset tsan -DCMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE=PRE_TEST
cmake --build --preset tsan --target core_tests --parallel 3
filter='TournamentTest.Parallel*:ParallelGenerationTest.WorkerCountDoesNotChangeSeedsOrShards'
filter+=':MatchSessionStoreTest.Concurrent*:GameSessionStoreTest.Concurrent*:GameSessionStoreTest.OnlyOneRequestGetsTheLastSlot'
TSAN_OPTIONS=halt_on_error=1 build/presets/tsan/tests/core_tests \
  --gtest_filter="$filter" --gtest_repeat=5
```

All seven tests passed in each of five repetitions under Clang 21 TSan. They cover worker scheduling and error propagation, reproducible dataset shards across worker counts, concurrent session edits and contention for the last game slot.

## Runtime limitations

LeakSanitizer requires a process outside a ptrace sandbox on this host. GCC 11 TSan stopped at startup with `unexpected memory mapping`, before executing project code. The thread checks above used Clang’s runtime. Optional LibTorch paths and third-party library internals were outside the verification scope.
