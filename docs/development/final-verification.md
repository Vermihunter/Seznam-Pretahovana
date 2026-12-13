# Final refactoring verification

## Checkout and build

The review used a clean detached worktree at `0117500`, GCC 11.4, CMake 4.2.3 and x86-64 Linux. Each preset started with an empty build directory. The workstation supplied the pinned dependency sources and CPU LibTorch 2.14.1. On a fresh machine, use the [build prerequisites](../build.md) and allow CMake to fetch dependencies.

```sh
export CMAKE_PREFIX_PATH=/absolute/path/to/libtorch
set -e
for preset in release debug neural-release neural-debug; do
    cmake --preset "$preset"
    cmake --build --preset "$preset" --parallel 8
    OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 ctest --preset "$preset"
done
```

For offline configuration, pass the paths to the cached sources through `FETCHCONTENT_SOURCE_DIR_CPP_DOTENV`, `FETCHCONTENT_SOURCE_DIR_DROGON`, `FETCHCONTENT_SOURCE_DIR_GOOGLETEST` and, for neural builds, `FETCHCONTENT_SOURCE_DIR_CLI11`. The HTTP tests need loopback access.

## Test results

| Preset | Passed | Skipped | Failed |
| --- | ---: | ---: | ---: |
| Classical Debug | 483 | 0 | 0 |
| Classical Release | 483 | 0 | 0 |
| Neural Debug | 533 | 1 | 0 |
| Neural Release | 533 | 1 | 0 |

Both neural builds skipped the CUDA predictor test with the installed CPU-only LibTorch. The CPU training smoke test generated four teacher games, compared three epochs of uninterrupted and resumed training, and loaded the exported model for inference. The suites also exercised deterministic rules and search, local tournaments, a full mock competition, checkpoint resume and move-fault recovery.

## Release search benchmark

Both revisions searched the same 15 positions to depth six with and without a 1 MiB transposition table. All 30 searches matched the saved moves, scores, depths, node counts and cutoffs. [M8.1 fixture and original measurement](../refactoring-baseline.md#representative-offline-release-benchmark)

| Variant | Nodes per run | Original M8.1 nodes/s | Rebuilt M8.1 nodes/s | Final nodes/s | Change vs. rebuilt |
| --- | ---: | ---: | ---: | ---: | ---: |
| Uncached | 1,328,644 | 26,324,201 | 26,710,523 | 26,465,738 | −0.9% |
| Cached | 745,643 | 21,286,335 | 21,205,243 | 21,252,041 | +0.2% |

The comparison used fresh Release binaries at `0d53ba5` and `0117500` on the same Ryzen 7 5800H. After builds and tests finished, each binary ran ten times with `taskset -c 4 <release-build>/benchmarks/search_benchmark`, alternating which revision ran first. Rates are medians of total nodes divided by total search time for each variant. Both observed ranges overlapped. These short runs did not control CPU frequency or thermal state.

## Compatibility with the baseline

The M8.1 Release binary generated two games with `generate-dataset --output data --games 2 --seed 19 --threads 1 --simulations 8`. The final binary resumed the same directory with two threads, read all 66 samples and generated zero new games.

Both revisions also ran `tournament --player-a random --player-b greedy --games 4 --seed 42 --threads 2`. The four exported game records matched on opening, seats, every move, final board and score after excluding per-move timing. The tracked configuration files matched the M8.1 revision.

## Code quality and sanitizers

`scripts/format.sh check` passed. Clang-tidy 21 checked 230 project translation units using the neural-enabled analysis preset and emitted no project diagnostics. Cppcheck 2.18.0 reproduced the seven reviewed diagnostics from M8.4. [Clang-tidy workflow](static-analysis.md) · [Cppcheck findings](cppcheck.md)

The sanitizer runs at `b7d7013` cover the same project sources as this checkout. Together ASan and UBSan passed 38 core tests and two offline CLI tests. TSan passed seven concurrency tests five times. [Sanitizer commands and runtime limits](sanitizers.md)

## Structure and documentation

- All 14 executable directories contain exactly `main.cpp` and `CMakeLists.txt`. Direct project dependencies for all 14 documented library targets matched the neural-enabled CMake Graphviz export. [Library ownership](library-targets.md)
- Doxygen generated the HTML index using `cmake --build --preset debug --target docs`. All 368 relative Markdown links and image references in the tested revision resolved, including linked heading anchors.
- Inkscape rendered all 11 board SVGs as PNGs. Mermaid CLI 11.12.0 rendered the architecture diagram with headless Chrome. [Board diagrams](../board-analysis/README.md) · [Architecture](../architecture.md)
- Tracked paths contained no build outputs, run directories, private logs or local environment files. A content scan found no private-key headers or matching provider-token patterns.

## Historical result

The README reports the saved official result of 1,732 stones and 35 wins in 100 games. The available evidence does not establish the submitted revision, player or search settings. All verification games used local players or the mock server. [Competition evidence](../competition/results.md)

## Visualization follow-up

The CLI smoke test passed on the synthetic fixtures. Running the CLI on the 100 archived competition logs reproduced the README overview, all four detail charts and the aggregate JSON byte for byte. The archive checksum matched the M8.1 inventory. The relative README image target resolved locally, and Inkscape rendered all five SVGs. [Competition report and chart provenance](../competition/results.md)
