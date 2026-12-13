# Neural player results

## Which player used the checkpoint best?

Neural alpha-beta won **5 of 8** against classical MCTS and **2 of 8** against material alpha-beta. The policy-only player lost all sixteen games against those two opponents. With the same checkpoint, searching ahead produced better outcomes than selecting moves directly from its policy on these openings. [Neural player benchmark](../../benchmarks/neural-players/README.md)

## How far does the comparison generalize?

Each matchup used four openings from both seats, one CPU worker, the M7.2 epoch-4 checkpoint and 100 ms per move. All players finished within the deadline. Four of neural alpha-beta's five wins against MCTS came from the first seat. A larger held-out opening set and additional checkpoints would test whether the advantage persists. [Per-seat results and checkpoint digest](../../benchmarks/results/neural-players-v1.json)
