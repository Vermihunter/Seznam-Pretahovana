# Přetahovaná

Přetahovaná is a two-player game on a 37-hole hexagonal board. Place a stone and each adjacent enemy stone with at least three neighbours of your colour flips. All captures happen together. When the board is full, the player with more stones wins. [Illustrated rules](docs/engine/rules.md)

This C++23 project implements the game, compares players using alpha-beta search, Monte Carlo tree search and neural networks, and runs matches through a competition client.

## Official competition result

**1,732 stones in 100 games** against the level-14 opponent. Total stones determined the competition score. The client won 34 of 50 games playing first and 1 of 50 playing second, for 35 wins and zero recorded timeouts. The saved logs do not identify the submitted player, Git revision or search settings. [Match report and evidence](docs/competition/results.md)

## Play a local game

From the repository root, build and run a game between the random and greedy players. The executable prints the final board and both stone counts. [Build prerequisites and tests](docs/build.md)

```sh
cmake --preset release
cmake --build --preset release --target local-game
./build/presets/release/app/local-game/local-game
```

## Repository guide

| Directory | What lives here |
| --- | --- |
| [app/](app/) | Executable entry points for local games, tournaments, training and competition. |
| [include/](include/) | Public C++ interfaces and template implementations, including the board and search players. |
| [src/](src/) | Library implementations and the runners behind the command-line tools. |
| [tests/](tests/) | Rule examples, search checks and client integration tests. |
| [benchmarks/](benchmarks/) | Benchmark drivers, fixed board positions and recorded measurements. |
| [docs/](docs/README.md) | The documentation index, organized by topic. |

## Documentation guide

- [Game engine](docs/engine/README.md) — Follow a capture, render a position or run a local tournament.
- [Board analysis](docs/board-analysis/README.md) — Locate the 37 numbered holes and inspect their neighbours.
- [Architecture](docs/architecture.md) — Trace a turn from the runner to the player and find the library responsible for each step.
- [Algorithms](docs/algorithms/README.md) — Explore alpha-beta search, Monte Carlo tree search, evaluation and endgame solving.
- [Offline training](docs/training/README.md) — Generate positions, train a neural player and evaluate a candidate.
- [Competition](docs/competition/README.md) — Configure the client, try the mock server and recover an interrupted match.
- [Experiments](docs/experiments/README.md) — Compare player results and inspect the openings and budgets behind them.
- [Development](docs/development/README.md) — Build the tools, run tests and generate the searchable C++ API reference.
