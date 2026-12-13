# Classical alpha-beta deadline polling

From the candidate checkout, run on an idle machine with Python 3 and a C++23 compiler. The baseline checkout must contain the per-node polling implementation.

```sh
git worktree add --detach ../pretahovana-per-node 0d53ba5
python3 benchmarks/deadline-polling/deadline-polling.py ../pretahovana-per-node . > deadline-results.json
```

The runner compiles each engine in a separate namespace with the same compiler and flags. It uses one worker, a 1 MiB transposition table per move, and material and vulnerability weights of 1. The report records both engine revisions, search header hashes, compiled polling intervals, CPU, kernel, Linux clocksource and compiler. Set `CXX` to select the compiler.

The first three games in the held-out v1 fixture supply opening, midgame and endgame positions. At depths 7, 8 and 6 respectively, each search has a finite 60 s deadline. The runner requires equal completed depth, move, score and visited nodes. Timed searches target depth 37 with 5, 25, 100 and 2,950 ms search windows. Each row records wall time through search return. Overshoot is the positive excess over that window. Throughput divides total visited nodes, including interrupted iterations, by total wall time. The variants alternate which one searches first.

Eight fresh four-move openings, seeds 781000–781007, each start two games with swapped seats. Each production alpha-beta player receives a 2,951 ms hard cap and reserves 1 ms to return. The repository game runner rejects late moves and scores forfeits. The report gives wins, awarded stones and timeouts by seat, plus the peak overrun of the 2,950 ms search window for each seat in each game. A game stops at the first hard-cap timeout.

For a smoke run, add `--positions 1 --budgets-ms 2 --pairs 1 --game-ms 5`. Use `--positions 0` to run matches alone or `--pairs 0` to run position measurements alone. This command extracts a compact report with all game results.

```sh
jq 'del(.positions.rows)' deadline-results.json > deadline-summary.json
```

## Results on the Ryzen 7 5800H

The baseline was `0d53ba5`. The candidate used the same revision with the polling changes applied. The report identifies the two search headers by SHA-256. The run used one worker on a Ryzen 7 5800H with Linux 6.8, the HPET clocksource and GCC 11.4 (`-std=c++23 -O3 -DNDEBUG`).

On all nine fixed-depth positions, the engines chose the same move and score and visited exactly the same 3,877,892 nodes in total. The baseline took 5.778 s and the candidate took 0.408 s, a 14.1× speedup on this machine.

| Search budget | Mean depth, baseline | Mean depth, candidate | Worst search overrun, baseline | Worst search overrun, candidate |
| ---: | ---: | ---: | ---: | ---: |
| 5 ms | 4.22 | 5.44 | 0.107 ms | 0.097 ms |
| 25 ms | 5.00 | 6.33 | 0.134 ms | 0.131 ms |
| 100 ms | 5.67 | 6.89 | 0.126 ms | 0.163 ms |
| 2,950 ms | 7.56 | 8.56 | 0.164 ms | 0.207 ms |

At 2,950 ms the candidate searched one or two plies deeper on every opening and midgame position. Both engines solved all three six-ply endgames. Across the nine positions the baseline visited 11.3 million nodes and the candidate visited 151.7 million.

| Candidate seat | Wins–losses | Candidate stones | Baseline stones | Hard-cap timeouts, either player |
| --- | ---: | ---: | ---: | ---: |
| First | 8–0 | 183 | 113 | 0 |
| Second | 1–7 | 125 | 171 | 0 |
| Total | 9–7 | 308 | 284 | 0 |

The candidate outscored the baseline across both seats on six opening pairs, tied one pair and lost one. Its largest in-game overrun of the search window was 0.157 ms, within the 1 ms return reserve. These results support adopting periodic polling on this laptop. The first player won 15 of 16 games, so the second-seat weakness remains.

[Full report with board positions, seeds, timings and game scores](../results/deadline-polling-v1.json)
