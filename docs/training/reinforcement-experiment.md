# Run an offline reinforcement experiment

## Run the CPU example

Build `nn-reinforce` in a LibTorch-enabled build directory. This small CPU
experiment generates one self-play game, trains one candidate, and plays both
seats of one held-out opening against each of the three opponents.

```bash
cmake --build build-neural --target nn-reinforce
cat > small-run.json <<'JSON'
{
  "self_play": { "games": 1, "simulations": 3, "node_limit": 8 },
  "training": { "steps": 1, "batch_size": 4 },
  "evaluation": { "pairs": 1, "simulations": 3, "node_limit": 8 }
}
JSON
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
./build-neural/app/nn-reinforce/nn-reinforce --output runs/smoke --random --config small-run.json
./build-neural/app/nn-reinforce/nn-reinforce --output runs/smoke --resume --iterations 2
```

## Choose initial weights

Use `--initial FILE` to start from a trained checkpoint. For pretrained weights,
pass each upstream dataset with `--exclude-dataset DIR` to keep its openings out
of evaluation. Use `--dataset DIR` to seed replay with the training partition
of a teacher dataset. Both flags are repeatable. `--replay DIR` selects a
dedicated replay directory, which defaults to `OUTPUT/replay`.

## Override experiment settings

The config file overrides individual fields of `config/reinforcement.json`.
One evaluation pair exercises the pipeline and yields an inconclusive decision
under the default 20-pair promotion policy. The command writes a JSON summary
with the champion path and per-iteration results to stdout.

## Resume the saved run

`OUTPUT/experiment.json` stores the resolved settings, seed, data sources and
iteration target. `OUTPUT/run/champion.json` points to the selected checkpoint.
Each `OUTPUT/run/iteration-N/` retains the games, candidate, training metrics
and full evaluation report. After stopping, use `--output DIR --resume` to
continue from the last published stage. Increasing `--iterations` extends the
same experiment.

[Documentation index](../README.md)
