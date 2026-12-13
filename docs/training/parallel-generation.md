# Generate and resume a dataset

## Configure workers

Call `generate_teacher_dataset(output, options)` from `<training/self_play/parallel_generation.hpp>`
to generate a complete offline dataset. Set `games`, `workers`, the base opening
`seed`, and the MCTS or alpha-beta teacher options. An optional positive
`move_time` gives each search a fresh deadline. With no deadline, the configured
simulation, depth, and node limits determine the search.

## Reproduce openings

IDs start at zero. Each game's opening seed is the base seed plus its ID, and
its MCTS search seed is the configured search seed plus the same ID, both modulo
2³². Each active worker owns its game, search tree and random generators. Fixed
work budgets reproduce the same shards across worker counts. A wall-clock
budget can change how far a search gets.

## Resume from completed games

The generator records the run settings in `generation.json`, checkpoints each
completed game under `.games/`, then publishes `manifest.json` once all games
are available. Final shards are hard links to the checkpoint data. After
publication the generator removes the checkpoint directory. Restart with the
same output and search settings to verify and reuse completed IDs. The worker
count can change. One generator at a time owns an output directory.

## Stop and report progress

An optional stop token cancels unfinished games. An optional progress callback
receives the number of games recovered, games newly saved, and total samples
after each new checkpoint. The return value contains the same counts.

[Training index](README.md) · [Documentation index](../README.md)
