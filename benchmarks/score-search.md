# Score search against the win-proof player

Both players used depth 37. Each opening was played twice with the seats swapped. The timed run allowed 2,950 ms per move. Five pairs ran concurrently on the development machine, which was also building the project during part of the run. Timed searches can choose different moves on a repeat run.

| Opening seed | Score player first | Score player second |
| --- | ---: | ---: |
| 26121700 | 18 | 21 |
| 26121701 | 18 | 18 |
| 26121702 | 21 | 17 |
| 26121703 | 21 | 16 |
| 26121704 | 23 | 15 |
| 26121705 | 22 | 16 |
| 26121706 | 19 | 18 |
| 26121707 | 24 | 16 |
| 26121708 | 21 | 18 |
| 26121709 | 21 | 18 |

The score player collected 381 stones and won nine games. The win-proof player collected 359 and won eleven. All twenty games finished legally within the deadline. On twelve other paired openings (seeds 26121800 through 26121811), limiting each player to 300,000 nodes per move produced a tie, 444 stones and twelve wins apiece.

To repeat the timed comparison through the tournament CLI, run from the worktree root.

```sh
./build/app/tournament/tournament \
  --player-a alpha-beta-score --player-b alpha-beta-proof --max-depth 37 \
  --seed 26121700 --games 20 --threads 5 --move-time-ms 2950
```

## Saved level-13 training positions

At the first decision with 17 or 18 empty cells in each of 20 previously completed games, each player searched the same board for 2,950 ms with a fresh cache. An independent terminal search graded their chosen moves whenever they differed. The score player improved the guaranteed final stone count on two positions (+3 and +1 stones), tied on seventeen and dropped one stone on one position. Both gains were from the first seat. These are replay decisions and do not measure a live win rate against the owl.
