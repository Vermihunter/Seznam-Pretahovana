# Training dataset format, version 2

A dataset is a directory containing `manifest.json` and one binary shard named
`<game_id>.cbor` per game. The filename uses the unsigned game ID in decimal.
The manifest is UTF-8 JSON. Each shard is one CBOR map. CBOR encodes multibyte
integers and IEEE 754 floating-point numbers in big-endian order.

Both the manifest and each shard carry `format` (the string
`pretahovana-training`), `version` (the unsigned integer 2 for new datasets), and `holes`
(the number of cells in the hex geometry). The manifest's `shards` array
lists each game's unsigned `game_id`, sample count (`samples`), file length
(`bytes`), and standard zlib CRC-32 (`crc32`) of the entire shard.

## Shard contents

| Field | Encoding and meaning |
| --- | --- |
| `game_id`, `opening_group`, `seed` | Unsigned integers up to 64 bits. Games with the same opening group belong in the same dataset split. |
| `teacher`, `model` | Text identifying the player and its checkpoint. The model can be null. |
| `budget` | Map with per-move `simulations`, `nodes`, `depth`, and `move_time_ms`. Each is an unsigned integer or null for unrestricted. |
| `samples` | Array of finalized positions in the order supplied by the writer. Each ply occurs at most once in a game. |

Each version 2 position is a seven-element array in this order.

1. Ply, the unsigned count of placements already made.
2. Side to move, unsigned 0 for first or 1 for second.
3. Mover's bitboard, unsigned 64-bit, with bit 0 representing hole 0.
4. Opponent's bitboard, encoded the same way.
5. Policy, an array of `holes` float32 probabilities in row-order hole index. Occupied holes have zero probability and legal holes share unit mass.
6. Final stone difference from the mover's perspective divided by `holes`, a float32 in [-1, 1].
7. Completed root child visits used for the policy target, a positive unsigned 64-bit count for MCTS or null for a teacher without visit statistics.

The reader also accepts version 1 shards. Their six fields map to the same position, policy, and value, with an unknown visit count.

## Reading and writing

Link against `pretahovana_training` and include `<training/dataset/dataset.hpp>`.
Call `DatasetWriter<Geometry>::add_game(metadata, samples)` for each game, then
`publish()` once. The destination must be a new directory under an existing
parent. A same-filesystem rename publishes the completed dataset atomically.
A killed writer can leave a hidden staging directory beside the destination.
A new writer can retry with the same destination.

Open `TrainingDataset<Geometry>` on the published directory. Iterate `index()`
to see game IDs and sample counts, then call `load_game(id)` for the games
you need. Only the manifest and the selected game's data are needed in memory.

## Collecting a teacher game

`collect_teacher_game(game_id, opening_seed, teacher_options)` plays both sides
offline. The seed determines four random opening placements. On the competition
board, that leaves 33 pre-move samples. Each sample's value is the mover's
final stone count minus the opponent's, divided by the board size.

```cpp
#include <config/mcts_config.hpp>
#include <training/self_play/teacher_game.hpp>

using namespace pretahovana;
using namespace pretahovana::training;

void write_example(const std::filesystem::path& output) {
    MctsTeacherOptions teacher{.search = load_mcts_options()};
    if (auto game = collect_teacher_game(1, 42, teacher)) {
        DatasetWriter<> writer(output);
        writer.add_game(game->metadata, game->samples);
        writer.publish();
    }
}
```

For both classical and neural MCTS, `root_policy_target()` returns the probability
of each hole and the sum of completed child visits. Occupied and unvisited holes
have zero probability. Retained visits count, so this sum can exceed the current
turn's simulation budget. With zero completed child visits, the target is empty.

The teacher stores this target before applying the move. By default it plays
the most visited move. Set `teacher.sample_visits = true` to draw a move from
that same distribution. For example, `generate-dataset --output games --temperature 1.5
--greedy-from-ply 12` enables sampling with weights proportional to visits raised to
the power `1 / 1.5`. Larger temperatures give less-visited moves more weight.
At ply 12 (including the four opening placements), the teacher switches to the
most visited legal move. At temperature zero, ties favor the lowest hole index.
The default teacher plays greedily; `--sample-visits` alone uses temperature 1
throughout. The opening seed determines sampling, and each sample stores the
original visit target. Use `endgame_empties = 0` so MCTS supplies visits
through the final move. Pass `AlphaBetaOptions` instead to collect material
alpha-beta games with a one-hot target for the chosen move.

An optional fourth argument is a cancellation callback, checked between moves
and before finalization. Cancellation or a search with no usable target returns
`std::nullopt` and discards every position from that game.

## Generating neural self-play games

In a LibTorch-enabled build, `nn-self-play` loads a frozen checkpoint once for both
seats. Each game starts with four seeded random placements. Its 33 remaining
positions are saved with the full root visit policy and the mover's final stone margin.

```bash
./build/app/nn-self-play/nn-self-play --model path/to/best.pt --output datasets/self-play \
  --games 8 --threads 2 --seed 42 --simulations 64 --device cpu \
  --temperature 1 --greedy-from-ply 12 --root-alpha 0.3 --root-fraction 0.25
```

Create the output's parent directory first. Temperature controls which move is
played. The noise fraction controls how much exploration is mixed into each root
search. Set either to zero to disable the corresponding randomness. Each shard
records the checkpoint ID, payload checksum, search settings and game seed.
Interrupt and rerun the same command to reuse completed games. The published
dataset can be passed directly to `nn-train --dataset`.

## Parallel generation and resume

Call `generate_teacher_dataset(output, options)` from `<training/self_play/parallel_generation.hpp>`
to generate a complete offline dataset. Set `games`, `workers`, the base opening
`seed`, and the MCTS or alpha-beta teacher options. An optional positive
`move_time` gives each search a fresh deadline. With no deadline, the configured
simulation, depth, and node limits determine the search.

IDs start at zero. Each game's opening seed is the base seed plus its ID, and
its MCTS search seed is the configured search seed plus the same ID, both modulo
2³². Each active worker owns its game, search tree and random generators. Fixed
work budgets reproduce the same shards across worker counts. A wall-clock
budget can change how far a search gets.

The generator records the run settings in `generation.json`, checkpoints each
completed game under `.games/`, then publishes `manifest.json` once all games
are available. Final shards are hard links to the checkpoint data. After
publication the generator removes the checkpoint directory. Restart with the
same output and search settings to verify and reuse completed IDs. The worker
count can change. One generator at a time owns an output directory.

An optional stop token cancels unfinished games. An optional progress callback
receives the number of games recovered, games newly saved, and total samples
after each new checkpoint. The return value contains the same counts.

## Symmetry augmentation

For a training position, draw one of the hex board's 12 orientations in memory.
Both relative stone masks and the teacher's move probabilities follow the same
rotation or reflection. The final stone margin still belongs to the original
mover. The dataset stores one copy of each position.

```cpp
#include <training/dataset/dataset.hpp>
#include <training/dataset/symmetry_augmentation.hpp>

using namespace pretahovana::training;

TrainingDataset<> dataset("build/teacher-demo");
auto game = dataset.load_game(0);
std::mt19937 rng(42); // Keep this generator across draws.
auto sample = augment_sample(game.samples.front(), rng);
```

For a specific orientation, pass an entry from
`pretahovana::HexSymmetry<>::all()` to `transform_sample`. Entry zero is the
original orientation. Use the same seed and sample order to replay random draws.

## Dataset splits and neural batches

Construct a `training::DatasetSplit<Geometry>` from one or more dataset directories.
It checks each shard, groups games by opening across all teachers, and assigns
whole groups using the split seed. By default 10% of groups go to validation,
10% to test, and the rest to training. Each held-out count rounds down, so a
small dataset can have an empty partition. Game IDs are local to each source.

Save `split.manifest()` as JSON to record canonical source paths, game IDs,
opening groups, teacher/model identities, shard checksums, and assignments.
`DatasetSplit<Geometry>::from_manifest(json)` reopens the sources and verifies
the recorded split. Both operations are available in the classical build.

In a neural build, stream one partition at a time. This example reads datasets
created in two separate directories.

```cpp
#include <training/supervised/training_batch.hpp>
#include <nlohmann/json.hpp>
#include <fstream>

using namespace pretahovana;
training::DatasetSplit<> split({"datasets/mcts", "datasets/alpha-beta"}, {.seed = 42});
std::ofstream("split.json") << split.manifest().dump(2) << '\n';
neural::BatchOptions epoch{.batch_size = 64, .shuffle_buffer = 512, .seed = 7};
neural::for_each_batch(split, training::Partition::train, epoch, [&](const neural::TrainingBatch& batch) {
    // batch.features [B, 2H], batch.legal [B, H], batch.policy [B, H], batch.value [B, 1]
    // split.games()[batch.rows[i].game_index] identifies row i's source game and teacher.
});
```

Training shuffles the game order and sample windows, then draws a symmetry per
row. Set `shuffle_buffer = 0` for source order and `augment_training = false` for
original orientations. Validation and test use source order and original orientations
by default. Set `augment_evaluation = true` to request transformed evaluation rows.
Change the epoch seed to vary training order and orientations reproducibly.

The index holds game metadata. The loader decodes one shard at a time and buffers
up to one shuffle window and one batch of samples. It emits the last partial batch.

## Policy and value loss

In a neural build, pass the network output and the matching batch to
`policy_value_loss` from `<training/supervised/policy_value_loss.hpp>`. The policy component
is the mean soft-target cross-entropy over boards. On each board, the network's
move probabilities are normalized over legal holes and weighted by the teacher's
move distribution. The value component is the mean squared error against the
final normalized stone margin. A batch contains at least one pre-move position.

```cpp
auto predictions = network->forward(batch.features);
auto loss = neural::policy_value_loss(predictions, batch);
loss.total.backward();
```

By default both components have weight 1. To include an L2 penalty, pass
`LossWeights{.policy = 1, .value = 1, .l2 = 0.0001}` and the parameters to
regularize, for example `network->parameters()`. The result exposes each
unweighted scalar and the weighted total. L2 uses the sum of squared parameter
values, including biases if supplied. For CUDA, place the legal mask and both
targets on the prediction device before computing the loss.

## Supervised training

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

AdamW updates the weights on training batches. After each epoch the trainer
scores the held-out validation games with gradients disabled. Each split reports
mean policy loss, value loss, weighted total loss, legal top-move accuracy and
mean absolute stone-margin error. A prediction counts as correct if its move
shares the teacher's highest probability.

The lowest validation total loss selects `best.pt`. For example, if epoch 2
was best, its checkpoint ID is `teacher-baseline/epoch-2` and `report.best_epoch`
is 2. The in-memory model holds the final epoch's weights.

## Persistent replay buffer

`ReplayBuffer` samples completed games from published datasets. The capacity
counts positions. New games enter in ingestion order, then source and game ID
order within a split. Eviction removes the oldest positions first, in shard row
order, so the oldest active game can contribute just its last few rows.

```cpp
#include <training/reinforcement/replay_buffer.hpp>

using namespace pretahovana::training;
ReplayBuffer<> replay("runs/replay", ReplayOptions{.capacity = 100000, .seed = 42});
replay.ingest(teacher_split, 0);
replay.ingest(self_play_split, 1);
auto batch = replay.sample_batch(64, {.teacher = 1, .latest = 3, .older = 1});
```

Supply existing `DatasetSplit` objects to `ingest`. Only training positions
enter the sampling pools. Opening groups keep their train or held-out status
across generations, even after eviction. An inconsistent split rejects the
whole ingestion. A game with a checkpoint ID is self-play. The highest
ingested training self-play generation is latest, even if an older generation
is ingested later.

Each draw chooses a nonempty pool by relative weight, then a position uniformly
with replacement. A zero weight excludes the pool. The default weights are
equal. Each sampled position gets a random board symmetry unless the caller
passes `false` as the third argument.

Keep the published datasets at their original paths. The buffer reads their
checksummed, versioned shards on demand and leaves them on disk after eviction.
Its own directory holds `replay.json` (settings and ingestion history) and
`sampling.rng` (random state after the last successful batch). Reopen with
`ReplayBuffer<> replay("runs/replay");`. Re-ingesting a game, including a copy
with the same game ID, shard length and checksum, keeps its original place.
One buffer instance owns the replay directory at a time.

## Reinforcement training loop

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

This call returns the first trained candidate for evaluation. Supply a
`CandidateEvaluation` callback on the next call with the same run directory.
Return the full `evaluate_candidate` report, or `std::nullopt` to pause with
evaluation pending. Each iteration records game and replay
position counts, optimizer steps, training samples, mean losses, policy accuracy,
and stone-margin error. Its directory contains the game shards, `candidate.pt`,
and separate generation, training and evaluation records.

A stop token can pause the loop. Generation resumes completed games. If training
stops before publication, that phase starts again from the same champion and
iteration-specific replay draws. A published candidate can be evaluated again
after an interrupted evaluation without repeating training. To extend a run,
increase the iteration limit. The worker count can change. Keep seed datasets
available when resuming. The run retains its checkpoints.

## Evaluating a candidate

`nn-evaluate` runs offline in a LibTorch build. The candidate plays the frozen
champion, capture-guided classical MCTS, and depth-four material-plus-vulnerability
alpha-beta. Each plays both seats on the same eligible boards from the v1
held-out fixture. The replay history excludes training openings, including
evicted games and rotated or reflected copies. For weights pretrained outside
that replay, pass each upstream dataset with `--exclude-dataset`.

```bash
./build/app/nn-evaluate/nn-evaluate \
  --candidate runs/trial/iteration-1/candidate.pt --champion best.pt \
  --replay runs/trial/replay --exclude-dataset datasets/pretraining \
  --pairs 4 --simulations 64 --node-limit 500 --device cpu > evaluation.json
```

Four pairs give eight games per opponent. Neural search chooses by visits and
uses zero root noise. The three MCTS players share the simulation cap and exact
endgame threshold. All four players share the node cap and optional move deadline.
Fixed-work evaluation is the default. Adding a deadline makes scores sensitive
to machine load.

The JSON report records both checkpoint IDs and payload checksums, search settings,
opening boards, scores by seat, wins, timeouts and mean move latency. Each pair's
margin is the candidate's awarded stones minus the opponent's, averaged over
the two seats. Positive margins favor the candidate. A timed-out player receives
zero awarded stones. Keep the report with the candidate for the promotion decision.

## Promoting a candidate

Set `options.promotion.minimum_pairs` and `options.promotion.minimum_mean_margin`
before starting the run. The defaults are 20 distinct paired openings and a
one-stone lead per game against the frozen champion. Both seats count equally.
The classical matches are retained as benchmarks. The run freezes the policy
in `run.json` so a restart uses the same thresholds.

| Champion match result | Decision | Next iteration starts from |
| --- | --- | --- |
| Fewer than the required pairs | Inconclusive | Current champion |
| Enough pairs, mean margin at or above the threshold | Accepted | Candidate |
| Enough pairs, mean margin at or below zero | Rejected | Current champion |
| Enough pairs, positive margin below threshold | Inconclusive | Current champion |

A failed, interrupted, incomplete, or mismatched tournament leaves the candidate
pending. Retry with the same checkpoint. A completed decision saves the full
tournament and the applied thresholds together in `iteration-N/evaluated.json`.
The run then publishes `champion.json` by atomic rename. Its `checkpoint` path
is relative to the run directory and its identity records the model ID and
payload checksum. If interrupted between writes, resume reconstructs the pointer
from the journal. Both checkpoints remain available after every outcome.

Each iteration starts a fresh AdamW optimizer from the selected weights. Replay
keeps the generated games even after rejection. Self-play seeds advance with the
iteration, and training draws are seeded by the replay seed and iteration number.
Retrying an interrupted training phase repeats those draws. Resuming a published
candidate skips training altogether.

## Running an offline reinforcement experiment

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

Use `--initial FILE` to start from a trained checkpoint. For pretrained weights,
pass each upstream dataset with `--exclude-dataset DIR` to keep its openings out
of evaluation. Use `--dataset DIR` to seed replay with the training partition
of a teacher dataset. Both flags are repeatable. `--replay DIR` selects a
dedicated replay directory, which defaults to `OUTPUT/replay`.

The config file overrides individual fields of `config/reinforcement.json`.
One evaluation pair exercises the pipeline and yields an inconclusive decision
under the default 20-pair promotion policy. The command writes a JSON summary
with the champion path and per-iteration results to stdout.

`OUTPUT/experiment.json` stores the resolved settings, seed, data sources and
iteration target. `OUTPUT/run/champion.json` points to the selected checkpoint.
Each `OUTPUT/run/iteration-N/` retains the games, candidate, training metrics
and full evaluation report. After stopping, use `--output DIR --resume` to
continue from the last published stage. Increasing `--iterations` extends the
same experiment.
