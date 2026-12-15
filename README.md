# Přetahovaná

Přetahovaná is a two-player game on a 37-hole hexagonal board. Place a stone and each adjacent enemy stone with at least three neighbours of your colour flips. All captures happen together. When the board is full, the player with more stones wins. [Illustrated rules](docs/engine/rules.md)

This C++23 project implements the game, compares players using alpha-beta search, Monte Carlo tree search and neural networks, and runs matches through a competition client.

## Run the recommended classical player

Use `alpha-beta-score` to play for final stone count. Here is a local match against
the greedy player, with each player taking each seat once:

```sh
cmake --preset release
cmake --build --preset release --target tournament
./build/presets/release/app/tournament/tournament --player-a alpha-beta-score --player-b greedy --max-depth 37 --move-time-ms 3000 --games 2 --seed 42
```

In the level-13 training comparison, all three finalists won every first-seat
game. The score player earned the most stones as second, the seat where the
two experimental players changed their opening decisions.
[Player choice, results and reproducible comparison](benchmarks/final-alpha-beta/README.md)

## Official competition result

![Competition overview showing 1,732 awarded stones, 100 completed games, 35 wins and zero timeouts](docs/competition/results/overview.svg)

The client logs cover all 100 games against the level-14 opponent. Total awarded stones determined the competition score. [Match report, charts and evidence](docs/competition/results.md)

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
| [benchmarks/](benchmarks/README.md) | Benchmark drivers, fixed board positions and recorded measurements. |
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
