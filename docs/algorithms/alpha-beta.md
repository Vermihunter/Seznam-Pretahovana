# Alpha-beta search

## Negamax and pruning

Every node asks what stone margin the **side to move** can secure. At a terminal board the answer is the actual margin. At the depth limit the evaluator estimates it. Negamax tries each placement, negates the opponent’s reply and keeps the largest result.

Suppose move A already guarantees +3. To challenge it, move B must survive every opponent reply. If one reply gives the opponent +2, B can yield at most −2 for us. Search can skip B’s remaining replies. In code, the child receives the reversed window `[-beta, -alpha]`. A score reaching `beta` is enough for a cutoff. [Search implementation](../../include/search/alphabeta/alpha_beta.hpp)

## Iterative deepening

Depths 1, 2, 3 and so on share one deadline and one node budget. Only a finished iteration replaces the chosen move and principal variation (the best line found). If depth four is interrupted, depth three’s move survives. Until depth one finishes, the fallback is the lowest legal hole. [Iterative search](../../include/search/alphabeta/iterative_deepening.hpp) · [Cache bounds and ordering](search-cache.md)

## Set search limits

Select `alpha-beta` in the tournament, training or competition client to play
iterative-deepening search with material evaluation. It searches up to four plies
by default. Use `--max-depth N` to set the usual depth and `--node-limit N` to cap work per move.

With `--endgame-empties 6`, the player attempts to solve the game once six or fewer
holes remain, even if this exceeds the usual depth. If the time or node budget
runs out, it uses the deepest completed search, or a legal fallback if none finished.
The default threshold of zero disables the extension. [Exact endgames](endgame.md)
The tournament's `--move-time-ms` sets the per-move deadline; the remote clients
use the server deadline and their configured submission reserve.

## Select the vulnerability player

The training and competition clients also accept `--player alpha-beta-vulnerability`,
which uses the same search with material and vulnerability both weighted at 1.
To try retaining the 1 MiB search table between turns, select
`--player alpha-beta-vulnerability-reuse`. Each game starts with an empty table.

## Run an offline pair

```sh
./build/app/tournament/tournament --player-a alpha-beta --player-b greedy --max-depth 4 --games 10 --seed 42
```

Games come in pairs with swapped sides. Omit `--output` to print JSON to standard output. Add `--move-time-ms 100` for a 100 ms budget per move.

[Algorithms index](README.md) · [Documentation index](../README.md)
