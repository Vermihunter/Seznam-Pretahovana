# Training dataset format, version 1

A dataset is a directory containing `manifest.json` and one binary shard named
`<game_id>.cbor` per game. The filename uses the unsigned game ID in decimal.
The manifest is UTF-8 JSON. Each shard is one CBOR map. CBOR encodes multibyte
integers and IEEE 754 floating-point numbers in big-endian order.

Both the manifest and each shard carry `format` (the string
`pretahovana-training`), `version` (the unsigned integer 1), and `holes`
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

Each position is a six-element array in this order.

1. Ply, the unsigned count of placements already made.
2. Side to move, unsigned 0 for first or 1 for second.
3. Mover's bitboard, unsigned 64-bit, with bit 0 representing hole 0.
4. Opponent's bitboard, encoded the same way.
5. Policy, an array of `holes` float32 probabilities in row-order hole index. Occupied holes have zero probability and legal holes share unit mass.
6. Final stone difference from the mover's perspective divided by `holes`, a float32 in [-1, 1].

## Reading and writing

Link against `pretahovana_training` and include `<training/dataset.hpp>`.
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
#include <training/teacher_game.hpp>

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

MCTS records the full normalized root visit distribution. By default it plays
the most visited move. Set `teacher.sample_visits = true` to draw a move from
that same distribution. Use `endgame_empties = 0` so MCTS supplies visits
through the final move. Pass `AlphaBetaOptions` instead to collect material
alpha-beta games with a one-hot target for the chosen move.

An optional fourth argument is a cancellation callback, checked between moves
and before finalization. Cancellation or a search with no usable target returns
`std::nullopt` and discards every position from that game.

## Parallel generation and resume

Call `generate_teacher_dataset(output, options)` from `<training/parallel_generation.hpp>`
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
#include <training/dataset.hpp>
#include <training/symmetry_augmentation.hpp>

using namespace pretahovana::training;

TrainingDataset<> dataset("build/teacher-demo");
auto game = dataset.load_game(0);
std::mt19937 rng(42); // Keep this generator across draws.
auto sample = augment_sample(game.samples.front(), rng);
```

For a specific orientation, pass an entry from
`pretahovana::HexSymmetry<>::all()` to `transform_sample`. Entry zero is the
original orientation. Use the same seed and sample order to replay random draws.
