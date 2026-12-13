# Split games and stream batches

## Split by opening

Construct a `training::DatasetSplit<Geometry>` from one or more dataset directories.
It checks each shard, groups games by opening across all teachers, and assigns
whole groups using the split seed. By default 10% of groups go to validation,
10% to test, and the rest to training. Each held-out count rounds down, so a
small dataset can have an empty partition. Game IDs are local to each source.

Save `split.manifest()` as JSON to record canonical source paths, game IDs,
opening groups, teacher/model identities, shard checksums, and assignments.
`DatasetSplit<Geometry>::from_manifest(json)` reopens the sources and verifies
the recorded split. Both operations are available in the classical build.

## Read a partition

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

## Shuffle and buffer rows

Training shuffles the game order and sample windows, then draws a symmetry per
row. Set `shuffle_buffer = 0` for source order and `augment_training = false` for
original orientations. Validation and test use source order and original orientations
by default. Set `augment_evaluation = true` to request transformed evaluation rows.
Change the epoch seed to vary training order and orientations reproducibly.

The index holds game metadata. The loader decodes one shard at a time and buffers
up to one shuffle window and one batch of samples. It emits the last partial batch.

[Training index](README.md) · [Documentation index](../README.md)
