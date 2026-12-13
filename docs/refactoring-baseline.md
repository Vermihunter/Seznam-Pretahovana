# Pre-refactoring baseline (M8.1)

Recorded on 2026-12-13 for [issue #255](https://github.com/Vermihunter/Seznam-Pretahovana/issues/255).
This record separates the saved competition from a new, offline measurement of
current main. No official match was started, resumed or replayed for this work.
No player, search setting, fixture or application code was changed.

## Revisions and evidence limits

| Reference | Revision / evidence |
| --- | --- |
| Main baseline at capture, verified through GitHub and `origin/main` | `0d53ba5a9e3ba6282ff12dc437fd11bfc9bf9808` |
| Initial checkout before this task | `fa7a84f048e7246ba74b9d18e4251af1746cae0f` (`chore/ignore-training-runs`); older than main |
| Build and benchmark below | Clean source at current main; subsequent edits are documentation/results only |
| Submitted competition commit | **Unavailable** in the saved competition evidence inspected |
| Submitted player and configuration | **Unavailable**; no saved command line, player name, evaluator weights, depth/node/time budgets or configured concurrency in the checkpoint/logs |

Do not treat current main, the initial checkout, or a nearby experimental build
as the submitted revision. The official `game_started` entries omit `git_commit`
and `player`; the checkpoint contains only `match_id`. Nonzero search depths and
node counts are insufficient to establish the exact player or its configuration.
An original invocation or revision-bearing build artifact would be needed to
close this provenance gap. The historical match cannot currently be reproduced
exactly from the saved evidence.

## Saved official competition

Local evidence: `runs/competition/match.json` and the 100
`logs/competition/1ca04bd6-589c-44d2-ae3d-cb2e79e81ca3/game-*.jsonl` files.
These paths are evidence references, not committed artifacts. No server-side
match summary was found there; the following is an aggregation of client logs.

| Seat | Finished | Won | Lost | Your stones | Opponent stones | Average your stones |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 50 | 34 | 16 | 983 | 867 | 19.66 |
| Second | 50 | 1 | 49 | 749 | 1101 | 14.98 |
| Total | 100 | 35 | 65 | 1732 | 1968 | 17.32 |

All 100 starts report level 14; all finishes report ply 37. The recorded interval
is 2026-12-13 00:23:04.929–01:07:57.365 UTC
(01:23:04.929–02:07:57.365 Europe/Prague).
There are 1,650 `move_chosen` and 1,650 `turn_resolved` events, zero chosen-move
fallbacks and no logged submission failures. At most one game is active in the
client timestamps; this is an observation, not proof of configured concurrency.
The logs contain no pairing/opening metadata sufficient to verify paired starts.

For local integrity checking, sort the log files by filename, construct one UTF-8
line per file as `<filename> <SHA-256 of raw file bytes>\n`, then SHA-256 the
concatenation. The result is
`8f49e7a3479d9e21942d2d31157c3adeb4388fd5e988d3a08fea1ab82d776440`.
Raw game logs, environment files, authentication values and model artifacts are
excluded from this change.

## Other experiments are separate evidence

Other local `logs/<timestamp>_<revision>/` directories and `runs/` studies are
training/experimental records. Their revision-bearing headers do not establish
the official match's revision. Existing `benchmarks/results/` reports likewise
retain their own provenance; none is substituted for the official result or the
new measurement below.

## Clean Release build and tests

The build directory `build/baseline-m8-release` did not exist before this task.
Previously downloaded dependency **sources** were reused; objects, executables
and test discovery were generated afresh. A fresh machine needs a C++23-capable
compiler, CMake 3.20+, Git, libcurl 7.80+, jsoncpp/UUID/zlib development packages,
Bash, Node.js, jq and the curl command. CI uses Ubuntu 24.04 and Node.js 22;
its system-package setup is in [Linux CI](../.github/workflows/ci.yml).
From the repository root:

```sh
cmake -S . -B build/baseline-m8-release \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DPRETAHOVANA_ENABLE_NEURAL=OFF \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DFETCHCONTENT_SOURCE_DIR_CPP_DOTENV="$PWD/build/_deps/cpp_dotenv-src" \
  -DFETCHCONTENT_SOURCE_DIR_DROGON="$PWD/build/_deps/drogon-src" \
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$PWD/build/_deps/googletest-src"
cmake --build build/baseline-m8-release --parallel 2
ctest --test-dir build/baseline-m8-release --output-on-failure --no-tests=error
```

For a machine without those source caches, omit the four `FETCHCONTENT_*`
arguments and allow CMake to download the pinned dependencies. Dependency source
revisions used here: cpp-dotenv `8ed6f82dd5fdd437f6c2820b37ef88103b4e8360`,
Drogon `a22956b82b6b221ceeff83913c3014ce0d048555` (v1.9.11), GoogleTest
`52eb8108c5bdec04579160ae17225d66034bd723` (v1.17.0).

Configure and clean build: **passed** (exit 0). CTest: **463/463 passed**,
0 failed, 22.15 seconds real time. This includes the LLM protocol/provider fixture
tests; no live provider credentials were used. Optional LibTorch/CUDA coverage
is not included in this classical build. CTest's competition-named
integration tests use the local mock server; they do not rerun the official match.

## Representative offline Release benchmark

Run after build/tests, with no build or test process in parallel:

```sh
./build/baseline-m8-release/benchmarks/search_benchmark \
  > build/baseline-m8-release/search.json
```

The benchmark (then `benchmarks/search_benchmark.cpp`, now [search throughput](../benchmarks/search-throughput/README.md)) uses the frozen v1 tuning fixture:
seeds 42–46, each at opening/midgame/endgame, 15 positions and 30 searches.
Each search uses `MaterialEvaluator`, target depth 6, a 2,000,000-node budget,
no wall-clock deadline, and either no transposition table or a fresh 1 MiB table.
Even seeds run cached first; odd seeds run uncached first. This is a classical
search microbenchmark, not a reconstruction of the submitted player or a
strength estimate. It checks matching moves/scores and completion at depth 6.

Hardware/environment: AMD Ryzen 7 5800H, x86-64, 8 cores / 16 threads,
31 GiB reported RAM, Ubuntu 22.04.5 LTS, Linux 6.8.0-149-generic.
CMake 4.2.3, GNU C++ 11.4.0, C++23 mode, Release flags `-O3 -DNDEBUG`,
no additional C++ flags; nlohmann-json 3.11.2; Node.js v24.22.1 for integration tests.
This is one unpinned laptop run; frequency, thermal state and background work
were not controlled. Compare deterministic nodes/moves/scores separately from
wall-clock variation. Aggregate throughput is total nodes divided by total
measured search seconds, not the mean of per-position rates.

The [compact JSON report](../benchmarks/results/refactoring-baseline-m8-1.json)
contains all per-position boards, sides, moves, scores, nodes, cutoffs, timings
and build metadata, plus the measured revision and hardware. All 30 searches
completed depth 6; each cached/uncached pair agreed on move and score.

| Variant | Searches | Total nodes | Total search time (ms) | Aggregate nodes/s |
| --- | ---: | ---: | ---: | ---: |
| Uncached | 15 | 1,328,644 | 50.472340 | 26,324,201 |
| Cached (1 MiB) | 15 | 745,643 | 35.029187 | 21,286,335 |

These very short timings are a reference observation, not a statistically
established speedup. The compiler reports `__cplusplus = 202100` for its C++23
mode; the raw report preserves that value.
