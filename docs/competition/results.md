# Official competition result

The client recorded **1,732 stones and 35 wins in 100 games** against the level-14 opponent on 13 December 2026. Total stones determined the competition score. [Scoring rules](competition-match.md)

## Result by seat

| Our seat | Games | Wins | Losses | Our stones | Opponent stones | Our stones per game |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 50 | 34 | 16 | 983 | 867 | 19.66 |
| Second | 50 | 1 | 49 | 749 | 1,101 | 14.98 |
| Both | 100 | 35 | 65 | 1,732 | 1,968 | 17.32 |

All 100 client logs end at ply 37 with a win or loss. There were zero recorded timeouts. The client completed the full quota. The saved evidence contains no server-side match summary or leaderboard rank. [Log inventory and integrity check](../refactoring-baseline.md#saved-official-competition)

## Explore the results

- [Score distribution](results/score-distribution.svg) shows how often each per-game stone award occurred.
- [Results by seat](results/results-by-side.svg) compares wins, losses and timeouts for the two seats.
- [Search performance](results/search-performance.svg) shows search time, completed depth and node throughput by ply.
- [Submission latency](results/submission-latency.svg) covers 1,650 resolved turns. Median submission and recovery time was 83.6 ms, P95 was 94.2 ms and P99 was 291.8 ms.

## Reproduce the charts

The offline CLI generated the overview, charts and summary from the archived client logs. The match checkpoint contains only the match ID, so an independent comparison with the server’s final score is unavailable. [Aggregate data](results/summary.json) · [CLI setup](../../tools/visualize-run/README.md)

```sh
python3 tools/visualize-run/visualize_run.py logs/competition --output docs/competition/results
```

## Which player competed?

The checkpoint records the match ID. The logs omit the submitted Git revision, player name, evaluator and search budgets. The later M8.1 Release benchmark has its own revision and measures search on fixed boards. Neither that build nor subsequent refactoring identifies the submitted configuration. [Revision evidence](../refactoring-baseline.md#revisions-and-evidence-limits)

## What explains the seat gap?

The second seat averaged 4.68 fewer stones per game. The logs lack the opening metadata needed to pair games, so the gap alone cannot establish how much came from seat order, the openings or the player's decisions. A follow-up could replay the same openings from both seats and compare second-seat opening choices under a fixed search budget. [Offline experiment results](../experiments/README.md)
