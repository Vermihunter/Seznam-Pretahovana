# Classical MCTS against the frozen alpha-beta player

Run the experiment on an idle Linux machine with Bash, Git, tar, jq, a C++23 compiler
and the nlohmann JSON headers. The script builds the match driver against pinned
revisions in a temporary directory. Run it from a clone containing those commits.

```sh
benchmarks/mcts-tuning/mcts-tuning.sh > /tmp/mcts-tuning.json
jq '.validation | {name, mcts, alpha_beta, simulations_per_second, process_peak_rss_kib}' /tmp/mcts-tuning.json
```

## Match and selection

The opponent is the frozen material-plus-vulnerability player selected in M5.4:
both weights are 1, all others are zero, depth is 4, its transposition table is
1 MiB, and its endgame extension is off. Both players get 30 ms per move.
Each match runs in a fresh process with one worker.

Tuning uses the first ten frozen v1 tuning openings (seeds 42–51), once from
each seat. The reference uses uniform rollouts, UCT exploration √2, seed 42,
a 10,000-simulation cap, tree reuse, block storage and no exact endgame shortcut.
Each tuning row changes one setting. We select the largest mean awarded stone
margin, deducting an additional 37 stones per MCTS timeout before averaging.
Ties favor the earlier row. Only the selected configuration plays the first
twenty held-out openings (seeds 7000–7019), again from both seats.

The allocation comparison runs the same driver against the revisions immediately
before and after #173, with the reference settings. It measures block storage and
selection-path reuse together. These two historical rows do not enter selection.

The simulator rate is total completed simulations divided by time spent inside
MCTS player calls, including resets for fresh-tree searches, exact solves and
late calls. Peak RSS is the high-water mark for the whole match process, including
both players and game histories. The JSON includes the exact configs, opening
seeds, both players' results by seat, compiler version and CPU. Wall-clock
deadlines make exact game outcomes and timings machine- and load-dependent.

## Local results

The table shows MCTS outcomes. Tuning and allocation rows have ten games per seat,
and validation has twenty. Both players finished every game without a timeout.

| Split | MCTS configuration | First wins | Second wins | Total wins | Mean stones | Sims/s | Peak RSS (KiB) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Tuning | Reference | 5 | 0 | 5/20 | 14.85 | 62,136 | 5,632 |
| Tuning | Capture gain | 3 | 1 | 4/20 | 13.30 | 37,742 | 6,180 |
| Tuning | Exploration 0.7 | 5 | 0 | 5/20 | 15.00 | 62,715 | 5,504 |
| Tuning | Exploration 2.0 | 5 | 0 | 5/20 | 15.50 | 62,552 | 5,376 |
| Tuning | Fresh tree each turn | 4 | 0 | 4/20 | 14.80 | 62,251 | 5,648 |
| Tuning | Solve at six empty holes | 4 | 0 | 4/20 | 14.35 | 42,218 | 5,868 |
| Allocation | Before #173 | 5 | 0 | 5/20 | 15.25 | 62,570 | 6,016 |
| Allocation | After #173 | 2 | 1 | 3/20 | 14.80 | 62,705 | 6,528 |
| Held-out | Exploration 2.0 | 6 | 2 | 8/40 | 15.075 | 62,687 | 5,888 |

Uniform rollouts with exploration 2.0 won selection on mean margin (−6.00 stones).
On the held-out split, MCTS averaged 17.35 stones playing first and 12.80 playing
second. Alpha-beta won 32/40 with 21.925 mean stones. This validates the selected
configuration against alpha-beta at 30 ms. Its advantage over the other MCTS
settings was measured only on the small tuning split.

The allocation revisions had similar throughput in these short games. For peak
heap and allocation counts from a longer fixed-work search, see the
[allocation measurements](../mcts-rollouts/README.md#node-allocation-and-tree-reuse).

[Full settings, split seeds and results by seat](../results/mcts-tuning-v1.json)

## Competition search budget

The client reserves 2,000 ms for submission. A full 5,000 ms turn therefore
allows up to 3,000 ms of search before accounting for delivery delay. On the
same twenty held-out openings, each player had this local budget. Four opening
pairs could run concurrently. Minimax used the same depth-four vulnerability
configuration as above. Both MCTS candidates reused the tree and completed
10,000 simulations on every turn handled by MCTS.

| MCTS candidate | MCTS wins as first | MCTS wins as second | Match (MCTS–minimax) | Mean stones (MCTS–minimax) |
| --- | ---: | ---: | ---: | ---: |
| Uniform, exploration 2.0 | 11/20 | 4/20 | 15–25 | 16.975–20.025 |
| Capture gain, exploration √2, exact last six | 17/20 | 6/20 | 23–17 | 18.825–18.175 |

There were zero timeouts across 80 games. Capture-guided MCTS had a 0.65-stone
average advantage on these openings, with most wins from the first seat.
[Configurations and scores for each opening](../results/mcts-competition-budget-v1.json)
