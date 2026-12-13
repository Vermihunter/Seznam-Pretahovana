# Reusing the alpha-beta search table between turns

The training and competition clients expose the candidate as `alpha-beta-vulnerability-reuse`. The baseline is `alpha-beta-vulnerability`. Both use a 1 MiB raw transposition table and material and vulnerability weights of 1. The candidate owns one table per player and clears it at the start of each game. A position found at another search depth can guide move ordering. Reusing its score requires the same depth.

## Replaying level-13 losses

We ran both players from each opening through all 16 second-seat decisions in three recorded losses. After comparing their choices, we applied the move actually played so both players saw the same next board. The order of the two searches alternated. The recorded scores identify the original games.

| Recorded score | Different choices | Deeper with reuse | Deeper with a fresh table |
| --- | ---: | ---: | ---: |
| 18–19 | 0 | 0 | 2 |
| 15–22 | 3 | 0 | 4 |
| 14–23 | 0 | 0 | 0 |

Both players completed exact searches on 21 of the 48 turns. Each selected 31 moves with proven losing outcomes and 17 whose outcomes were unresolved. Neither ran past the 2,951 ms cap in these replays. In the 18–19 loss, both searched 10 plies and chose hole 23 on ply 15. The opponent can force a win by replying at hole 31.

## Paired games

Each opening started with four seeded random placements and was played twice with the seats swapped. Games used one worker, depth 37 and a hard limit of 2,951 ms per move, including the player's 1 ms reserve. The game runner measured the full call and enforced the limit. The benchmark ran in Release mode on an AMD Ryzen 7 5800H with GNU 11.4.0, pinned to logical CPU 4. Replay measurements overlapped a Release build pinned to other cores.

| Openings | Reuse wins | Baseline wins | Reuse stones | Baseline stones |
| --- | ---: | ---: | ---: | ---: |
| First four | 5 | 3 | 150 | 146 |
| Next four | 4 | 4 | 148 | 148 |
| All eight | 9 | 7 | 298 | 294 |

With the same eight openings as second, reuse won 2 games and averaged 17.125 stones. The baseline won 1 and averaged 16.875. Neither player timed out. The first four openings accounted for the entire net gain. The second four tied on both wins and stones in each seat. Treat the candidate as an experiment for level-13 training. [Game scores, replay choices, depths and times](../results/per-game-cache-v1.json)

## Reproduce locally

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target cache_reuse_match cache_reuse_replay
taskset -c 4 ./build/benchmarks/cache_reuse_replay benchmarks/positions/level13-replay-fixture.json > replay.json
taskset -c 4 ./build/benchmarks/cache_reuse_match 812610 812611 812612 812613 > screen.json
taskset -c 4 ./build/benchmarks/cache_reuse_match 812614 812615 812616 812617 > confirmation.json
```
