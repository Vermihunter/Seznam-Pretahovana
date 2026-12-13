# Official competition result

The client recorded **1,732 stones and 35 wins in 100 games** against the level-14 opponent on 13 December 2026. Total stones determined the competition score. [Scoring rules](competition-match.md)

## Result by seat

| Our seat | Games | Wins | Losses | Our stones | Opponent stones | Our stones per game |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 50 | 34 | 16 | 983 | 867 | 19.66 |
| Second | 50 | 1 | 49 | 749 | 1,101 | 14.98 |
| Both | 100 | 35 | 65 | 1,732 | 1,968 | 17.32 |

All 100 client logs end at ply 37 with a win or loss. There were zero recorded timeouts. The client completed the full quota. The saved evidence contains no server-side match summary or leaderboard rank. [Log inventory and integrity check](../refactoring-baseline.md#saved-official-competition)

## Which player competed?

The checkpoint records the match ID. The logs omit the submitted Git revision, player name, evaluator and search budgets. The later M8.1 Release benchmark has its own revision and measures search on fixed boards. Neither that build nor subsequent refactoring identifies the submitted configuration. [Revision evidence](../refactoring-baseline.md#revisions-and-evidence-limits)

## What explains the seat gap?

The second seat averaged 4.68 fewer stones per game. The logs lack the opening metadata needed to pair games, so the gap alone cannot establish how much came from seat order, the openings or the player's decisions. A follow-up could replay the same openings from both seats and compare second-seat opening choices under a fixed search budget. [Offline experiment results](../experiments/README.md)
