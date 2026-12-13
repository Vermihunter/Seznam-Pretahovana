# Monte Carlo tree search

## Follow one simulation

Classical MCTS selects a path, expands at most one child, plays a rollout and backs up the reward. A cancelled iteration can leave an allocated child with zero visits. The final move uses completed root-child visits, including retained visits. [Iteration](../../include/search/mcts/mcts_iteration.hpp) · [UCT, PUCT and reward signs](mcts-selection.md)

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

Set `"endgame_empties": 6` to try an exact solve at six empty holes. Zero disables the switch. [Endgame behaviour and reported rewards](endgame.md)

## Supply custom policies

In C++, `MctsPlayer::set_policies` accepts optional callbacks for child selection,
action priors indexed by hole, and nonterminal leaf values. The leaf callback receives
an owned board and side to move. It returns a finite value in `[-1, 1]` for that side,
or `std::nullopt` to cancel the iteration. Terminal leaves use the terminal reward.
Replacing policies clears the tree. After a search, `root_visit_distribution()` gives
the normalized cumulative child visits, including visits retained from earlier turns. [MCTS tournament report fields](../engine/mcts-tournament-report.md)

[Documentation index](../README.md)
