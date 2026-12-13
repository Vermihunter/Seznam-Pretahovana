# Run a reinforcement iteration

## Generate games and train a candidate

In a LibTorch build, `run_reinforcement` generates games with a frozen champion,
ingests them into the run's replay buffer, and fits a separate candidate with
AdamW. The run keeps a copy of the initial checkpoint in `initial.pt` and every
candidate in its own iteration directory. Only an explicit evaluation decision changes which checkpoint plays the
next iteration.

```cpp
#include <config/mcts_config.hpp>
#include <training/reinforcement/reinforcement.hpp>

using namespace pretahovana;
neural::ReinforcementOptions options;
options.self_play.search = load_mcts_options();
options.self_play.search.simulation_limit = 64;
options.self_play.temperature.greedy_from_ply = 12;
options.iterations = 2;
options.games = 4;
options.training_steps = 8;
options.batch_size = 32;
auto report = neural::run_reinforcement("runs/trial", "best.pt", options);
```

## Evaluate the candidate

This call returns the first trained candidate for evaluation. Supply a
`CandidateEvaluation` callback on the next call with the same run directory.
Return the full `evaluate_candidate` report, or `std::nullopt` to pause with
evaluation pending. Each iteration records game and replay
position counts, optimizer steps, training samples, mean losses, policy accuracy,
and stone-margin error. Its directory contains the game shards, `candidate.pt`,
and separate generation, training and evaluation records.

## Resume an interrupted iteration

A stop token can pause the loop. Generation resumes completed games. If training
stops before publication, that phase starts again from the same champion and
iteration-specific replay draws. A published candidate can be evaluated again
after an interrupted evaluation without repeating training. To extend a run,
increase the iteration limit. The worker count can change. Keep seed datasets
available when resuming. The run retains its checkpoints.

[Training index](README.md) · [Documentation index](../README.md)
