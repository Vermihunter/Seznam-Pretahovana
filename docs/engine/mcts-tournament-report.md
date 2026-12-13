# Inspect an MCTS tournament report

## Run a pair

```sh
./build/app/tournament/tournament --player-a mcts --player-b greedy --games 2
```

The command prints JSON to standard output. In each game's move list, the turns played by MCTS carry an `mcts` object.

## Read one move

| Field | What it counts |
| --- | --- |
| `completed_simulations` | Simulations completed during this move's search. |
| `root_visits` | New visits per hole during this search. An occupied hole has a null entry. Move selection also uses visits retained from earlier turns. |
| `tree_nodes` and `reused_nodes` | Total allocated nodes and the subset retained from the previous search. |
| `max_depth` | Deepest allocated node in plies from the current root. An interrupted expansion can add a node and increase depth before a simulation completes. |

Tournament moves record thinking time in `thinking_ns`. Remote `move_chosen` log entries use the same MCTS fields and record search time in `search_us`. [Remote game logs](../competition/client.md#inspect-game-logs) · [MCTS algorithm](../algorithms/mcts.md)
