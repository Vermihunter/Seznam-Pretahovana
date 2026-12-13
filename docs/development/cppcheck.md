# Run Cppcheck

## Reproduce the scan

With **Cppcheck 2.18.0** on your PATH, run the following from the repository root. Read the diagnostics on standard error. The script uses Cppcheck’s default report-only exit behaviour.

```sh
scripts/cppcheck.sh
```

The script selects tracked C++ headers and sources in `app/`, `benchmarks/`, `include/`, `src/` and `tests/`. It enables warning, performance and portability checks in C++23 mode. It checks the deadline benchmark as both a driver and a current-engine variant. [Scan script](../../scripts/cppcheck.sh)

## Coverage limits

This source scan uses the project include directory and Cppcheck’s GoogleTest model. It omits generated JSON converter bodies and external library implementations. Normal analysis limits branch exploration and the script considers up to twelve preprocessor configurations per file. Use the [compilation-database checks](static-analysis.md) and regression tests alongside it.

## M8.4 findings

The final scan covered 458 tracked files and completed without parser errors. Seven diagnostics remained after review. All seven stay visible.

| Diagnostic | Count | Review |
| --- | ---: | --- |
| `invalidContainer` | 1 | The MCTS pool is a `std::deque`. Appending at the end preserves pointers to existing elements. The test deliberately saves and compares those addresses across 1,024 appends. [Pool definition](../../include/search/mcts/mcts_node.hpp) · [Growth test](../../tests/mcts_node_test.cpp) |
| `returnStdMoveLocal` | 1 | The returned optional is a reference to a subobject of a local variant. Moving it transfers the issued game before the variant is destroyed. [Scheduler](../../src/http/competition/game_scheduler.cpp) |
| `useInitializationList` | 1 | The transport initializes the libcurl runtime before constructing the state that allocates its easy handle. [Transport constructor](../../src/http/client/transport.cpp) |
| `passedByValueCallback` | 4 | Drogon forwards parsed route strings as rvalues into the game and match callbacks. The handlers accept ownership by move. [Game handlers](../../src/mock_server/controllers/games_controller.cpp) · [Match handlers](../../src/mock_server/controllers/matches_controller.cpp) |

The review removed redundant configuration copies and made the match-list lifetime explicit. The padded-board checks still run at compile time. No actionable findings remain from this scan.
