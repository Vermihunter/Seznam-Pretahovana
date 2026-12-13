# Dataset format, version 2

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

[Documentation index](../README.md)
