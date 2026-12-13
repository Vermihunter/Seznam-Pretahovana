# Offline training

## Follow a position through training

| Stage | What happens to one position |
| --- | --- |
| Generate | MCTS records normalized child visits as the policy target. The finished game supplies the value target for the player who was to move. [Teacher targets](generation.md) |
| Persist | A game shard stores the samples. The manifest indexes published games. [Dataset format](dataset-format.md) |
| Train | Keep games from the same opening together when splitting. Transform the board and policy together during augmentation, then fit both heads. [Splits](dataset-splits.md) · [Symmetry](augmentation.md) · [Loss](loss.md) |
| Evaluate | Supervised training exports the best validation checkpoint. Reinforcement training evaluates a candidate against the frozen champion before promotion. [Supervised checkpoints](quickstart.md#choose-a-checkpoint-or-resume) · [Promotion policy](promotion.md) |

## First run

- [Generate a dataset and train a model](quickstart.md)

## Create a dataset

- [Collect a teacher game](generation.md)
- [Generate games from a neural checkpoint](neural-self-play.md)
- [Generate and resume a dataset](parallel-generation.md)
- [Dataset format, version 2](dataset-format.md)

## Train a model

- [Apply a board symmetry](augmentation.md)
- [Split games and stream batches](dataset-splits.md)
- [Compute policy and value loss](loss.md)
- [Train a supervised model](supervised.md)

## Run a reinforcement experiment

- [Run an offline reinforcement experiment](reinforcement-experiment.md)
- [Persistent replay buffer](replay.md)
- [Run a reinforcement iteration](reinforcement.md)
- [Evaluate a candidate](candidate-evaluation.md)
- [Promote a candidate](promotion.md)

[Documentation index](../README.md)
