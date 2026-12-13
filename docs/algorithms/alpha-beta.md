# Configure alpha-beta search

## Set search limits

Select `alpha-beta` in the tournament, training or competition client to play
iterative-deepening search with material evaluation. It searches up to four plies
by default. Use `--max-depth N` to set the usual depth and `--node-limit N` to cap work per move.

With `--endgame-empties 6`, the player attempts to solve the game once six or fewer
holes remain, even if this exceeds the usual depth. If the time or node budget
runs out, it uses the deepest completed search, or a legal fallback if none finished.
The default threshold of zero disables the extension.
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

## Search for a forced win

The `alpha-beta-proof` player uses material and vulnerability alpha-beta. With 18 or fewer empty holes it saves a fallback, then searches for a forced win within the same move deadline. A completed proof is recorded as `forced_win` in the turn log. Use a Release build with CPU-native optimizations for timed local or server runs.

```bash
./build/app/train/train --url https://pretahovana.prcek.io --player alpha-beta-proof --max-depth 37 --level 13 --side second --games 1 --concurrency 1
```

[Algorithms index](README.md) · [Documentation index](../README.md)
