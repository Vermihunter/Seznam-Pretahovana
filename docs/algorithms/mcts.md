# Monte Carlo tree search

## Set the search budget

The classical MCTS configuration lives in [config/mcts.json](../../config/mcts.json).
Edit the UCT exploration constant, per-move simulation cap, seed, or rollout strategy
there. Select `--player mcts` in train or compete, or `--player-a mcts` /
`--player-b mcts` in tournament. All three commands accept `--mcts-config FILE`
to load a different configuration.

## Reuse the search tree

After a move and its reply, MCTS keeps the subtree
that matches both stone colors and the side to move. Each turn gets a fresh simulation
budget and uses the configured seed. Starting a new game clears the tree.
Use `--node-limit N` to cap stored nodes per player, including the root and retained
descendants. A full tree selects by completed visits, with the lowest legal hole as
the fallback when no child has a visit.

## Choose a rollout strategy

The default `"rollout": "uniform_random"` samples all legal moves during simulation.
Set `"rollout": "capture_gain"` to prefer the move that immediately flips the most
opponent stones. Ties are sampled uniformly, including positions where no move captures.

## Switch to the endgame solver

Set `"endgame_empties": 6` in the MCTS config to switch to alpha-beta when six or fewer
holes remain at the start of a turn. Zero (the default) disables the switch. The solver
uses the same move deadline and node limit. If time or nodes run out, it plays the
best move from its deepest completed search, or the lowest legal hole if none finished.
On solver turns, `mcts.endgame` reports nodes visited, completed depth and the exact
stone margin divided by board size from the mover's perspective. This `exact_reward`
is null until the search reaches the end of the game.

## Supply custom policies

In C++, `MctsPlayer::set_policies` accepts optional callbacks for child selection,
action priors indexed by hole, and nonterminal leaf values. The leaf callback receives
an owned board and side to move. It returns a finite value in `[-1, 1]` for that side,
or `std::nullopt` to cancel the iteration. Terminal leaves use the terminal reward.
Replacing policies clears the tree. After a search, `root_visit_distribution()` gives
the normalized cumulative child visits, including visits retained from earlier turns.

## Inspect a tournament run

```sh
./build/app/tournament/tournament --player-a mcts --player-b greedy --games 2
```

Each MCTS move in a tournament report or a remote `move_chosen` log entry has an
`mcts` object. It records completed simulations, allocated tree nodes, maximum tree
depth in plies from the current position, and root visits by hole index. An occupied
hole has `null` visits. Root visit counts in the report cover the current search.
Move selection also uses visits retained from earlier turns. `reused_nodes` counts
the retained nodes included in `tree_nodes`. An interrupted
expansion counts toward tree size and depth. Move timing is in `thinking_ns` for tournaments
and `search_us` for remote logs.

[Documentation index](../README.md)
