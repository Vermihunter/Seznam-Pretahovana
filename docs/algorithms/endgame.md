# Exact endgames

## Search to the last placement

With six empty holes, six plies reach a full board on every line. Completing that depth determines the best final stone margin under optimal play. Alpha-beta’s `--endgame-empties` can extend the usual maximum depth. A deadline or exhausted node budget can still interrupt the solve. [Alpha-beta player](../../include/players/classical/alpha_beta_player.hpp)

## Switch from MCTS

The MCTS configuration has its own `endgame_empties` threshold. At or below it, the player switches at the root to alpha-beta under the same move limits. A completed solve reports `exact_reward` as the mover’s stone margin divided by board size. An incomplete solve leaves that field null and can still supply a legal move. [MCTS configuration](mcts.md)

## Search for a forced win

The `alpha-beta-proof` player uses material and vulnerability alpha-beta. With 18 or fewer empty holes it saves a fallback, then searches for a forced win within the same move deadline. A completed proof is recorded as `forced_win` in the turn log. Use a Release build with CPU-native optimizations for timed local or server runs.

```bash
./build/app/train/train --url https://pretahovana.prcek.io --player alpha-beta-proof --max-depth 37 --level 13 --side second --games 1 --concurrency 1
```

## Prove a stone total

On the 37-hole board, guaranteeing 19 stones proves a win. The `alpha-beta-score` player starts from a fallback at 18 or fewer empty holes and probes achievable stone totals. A successful probe supplies a move and raises the lower bound. A failed probe lowers the upper bound. When both meet at `s`, the exact margin is `2 * s - 37`. An interrupted probe leaves the latest completed guarantee or fallback in place. [Score player](../../src/search/alphabeta/score_player.cpp)

The release solver reuses a proof bound when the relevant local position repeats.
A stone outside the empty holes and their first two neighbour rings can neither
flip nor affect a future flip. Its owner contributes a fixed offset to the
target stone count. The solver removes that offset before caching the bound and
handles the last two placements directly. Tests compare both the exact score
and the selected move with exhaustive play. [Proof regression tests](../../tests/score_proof_test.cpp)

The score and win-proof players can prefer different moves. In one 20-game comparison the score player won nine games but collected 381 stones, against 359 for the win-proof player. [Paired results and replay analysis](../../benchmarks/score-search/README.md)
