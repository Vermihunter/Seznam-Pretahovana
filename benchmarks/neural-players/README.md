# Neural players against classical search

The M7.2 checkpoint `model/epoch-4` played the classical MCTS and material alpha-beta
players on opening seeds 7000–7003. Each matchup has eight games, with both seats
on each opening. Both players had 100 ms per move. The run used one tournament
worker on an AMD Ryzen 7 5800H, CPU LibTorch 2.14.1, and a Release build with GCC 11.4.

Alpha-beta searched up to depth 6 with a 1 MiB transposition table. Neural alpha-beta
evaluated leaves with the value head and used classical move ordering. Both MCTS
variants used the project configuration with a 1,000-simulation cap and an exploration
constant of √2. Classical MCTS used uniform random rollouts with seed 42. Endgame
extensions were off and all players had an unlimited node budget.

## Results

Wins and mean stones are from the neural player's perspective. Each seat has four games.
Mean move time covers accepted moves and excludes model loading. Timeouts are listed
for the neural player and its opponent, in that order.

| Neural player | Opponent | Wins as first | Wins as second | Mean stones | Mean move (ms) | Timeouts |
|---|---|---:|---:|---:|---:|---:|
| neural-policy | mcts | 0 | 0 | 8.88 | 0.22 | 0 / 0 |
| neural-policy | alpha-beta | 0 | 0 | 10.13 | 0.19 | 0 / 0 |
| neural-value | mcts | 1 | 0 | 12.38 | 0.18 | 0 / 0 |
| neural-value | alpha-beta | 0 | 0 | 11.38 | 0.16 | 0 / 0 |
| neural-alphabeta | mcts | 4 | 1 | 20.00 | 71.02 | 0 / 0 |
| neural-alphabeta | alpha-beta | 2 | 0 | 17.13 | 72.62 | 0 / 0 |
| neural-mcts | mcts | 1 | 0 | 15.88 | 60.72 | 0 / 0 |
| neural-mcts | alpha-beta | 2 | 0 | 16.63 | 61.18 | 0 / 0 |

## Reproduce

From the repository root, with the neural Release build and the same checkpoint:

```sh
benchmarks/neural-players/neural-players.sh ./build-neural/app/tournament/neural-tournament \
  logs/neural-pretraining/mcts-256-seed42/model/best.pt > comparison.json
```

The recorded run pinned the process to logical CPU 6 with `taskset -c 6`. The
script sets OpenMP and MKL to one thread. Wall-clock searches can vary by machine
and system load. The result file records both opponents' mean move time, per-seat
scores, and the checkpoint SHA-256. A null node limit denotes an unlimited budget.
[Machine-readable comparison](../results/neural-players-v1.json)
