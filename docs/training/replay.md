# Persistent replay buffer

## Create a replay buffer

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

## Ingest training positions

Supply existing `DatasetSplit` objects to `ingest`. Only training positions
enter the sampling pools. Opening groups keep their train or held-out status
across generations, even after eviction. An inconsistent split rejects the
whole ingestion. A game with a checkpoint ID is self-play. The highest
ingested training self-play generation is latest, even if an older generation
is ingested later.

## Sample from the pools

Each draw chooses a nonempty pool by relative weight, then a position uniformly
with replacement. A zero weight excludes the pool. The default weights are
equal. Each sampled position gets a random board symmetry unless the caller
passes `false` as the third argument.

## Reopen the buffer

Keep the published datasets at their original paths. The buffer reads their
checksummed, versioned shards on demand and leaves them on disk after eviction.
Its own directory holds `replay.json` (settings and ingestion history) and
`sampling.rng` (random state after the last successful batch). Reopen with
`ReplayBuffer<> replay("runs/replay");`. Re-ingesting a game, including a copy
with the same game ID, shard length and checksum, keeps its original place.
One buffer instance owns the replay directory at a time.

[Documentation index](../README.md)
