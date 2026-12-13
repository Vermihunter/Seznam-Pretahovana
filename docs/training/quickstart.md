# Generate a dataset and train a model

## Generate teacher games

Generate offline MCTS self-play games with the classical build. The dataset tools require zlib 1.2.9 or later (Ubuntu package `zlib1g-dev`).

```sh
cmake -S . -B build
cmake --build build --target generate-dataset --parallel
./build/app/generate-dataset/generate-dataset --output build/teacher-demo --games 4 --threads 2 --seed 42 --simulations 64
```

Four completed games produce 132 training samples. The command writes a manifest and one checksummed binary shard per game. Progress goes to stderr and the final JSON summary goes to stdout. Rerun the same command to resume. For alpha-beta self-play, use a fresh output directory and replace `--simulations 64` with `--teacher alphabeta --max-depth 2`. Run with `--help` for all options. [Dataset format and API](dataset-format.md)

## Train the first model

Build `nn-train` with the [optional LibTorch configuration](../build.md#optional-neural-build). Train both heads of the [policy/value network](../algorithms/neural.md) on the generated positions. For this
four-game example, reserve one of the four opening groups for validation.

```sh
./build-neural/app/nn-train/nn-train --dataset build/teacher-demo --output build/teacher-model \
  --validation-percent 25 --epochs 3 --device cpu
./build-neural/app/nn-train/nn-train --output build/teacher-model --resume --epochs 5 --device cpu
```

## Choose a checkpoint or resume

`build/teacher-model/best.pt` contains the weights from the epoch with the lowest
validation loss. `training.pt` records the latest completed epoch, AdamW state,
settings and dataset split. Keep the source datasets at their original paths to
resume. The second command trains two more epochs. To start a new run from the
best weights, pass `--warm-start build/teacher-model/best.pt` with a dataset and
a new output directory.

`nn-reinforce` runs offline self-play, trains a candidate, and evaluates it against the champion. [Start or resume a reinforcement experiment](reinforcement-experiment.md)

[Documentation index](../README.md)
