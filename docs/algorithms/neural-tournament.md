# Play a neural tournament

## Select players and a checkpoint

The optional build provides `neural-tournament`, `neural-train`, and `neural-compete`.
They accept the same game and search options as their classical counterparts, plus
`neural-policy`, `neural-value`, `neural-alphabeta`, and `neural-mcts` as player names.
Pass a frozen checkpoint with `--model`. The two tournament seats share that checkpoint.
`--device` accepts `cpu`, `cuda`, or `auto` (default). For example, run an offline pair:

```sh
./build-neural/app/tournament/neural-tournament --model build/teacher-model/best.pt --device cpu \
  --player-a neural-mcts --player-b alpha-beta --games 2 --seed 7000 --move-time-ms 100
```

## Configure search and read the report

Neural alpha-beta uses the value head for leaf evaluation. Add `--policy-ordering on` to
also order moves with the policy head (default off). Use `--mcts-config FILE` to set the
PUCT exploration constant, simulation cap, and root endgame threshold for neural MCTS.
The tournament JSON includes the model ID, resolved device, per-seat scores, and move timings.
[Paired neural-player benchmark](../../benchmarks/neural-players/README.md)

[Algorithms index](README.md) · [Documentation index](../README.md)
