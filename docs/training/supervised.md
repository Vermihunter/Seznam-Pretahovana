# Train a supervised model

## Run the trainer

Use `train_supervised` from `<training/supervised/supervised_training.hpp>` with a persisted
dataset split that includes both training and validation games.

```cpp
neural::SupervisedOptions options{.epochs = 5, .learning_rate = 0.001,
                                  .device = neural::select_device("auto"),
                                  .batches = {.batch_size = 64, .seed = 42}};
at::manual_seed(options.batches.seed); // Reproduce the initial weights as well.
neural::PolicyValueNetwork model(neural::PolicyValueOptions{});
auto report = neural::train_supervised(*model, split, options, "best.pt", "teacher-baseline");
```

## Read epoch metrics

AdamW updates the weights on training batches. After each epoch the trainer
scores the held-out validation games with gradients disabled. Each split reports
mean policy loss, value loss, weighted total loss, legal top-move accuracy and
mean absolute stone-margin error. A prediction counts as correct if its move
shares the teacher's highest probability.

## Select the checkpoint

The lowest validation total loss selects `best.pt`. For example, if epoch 2
was best, its checkpoint ID is `teacher-baseline/epoch-2` and `report.best_epoch`
is 2. The in-memory model holds the final epoch's weights.

[Training index](README.md) · [Documentation index](../README.md)
