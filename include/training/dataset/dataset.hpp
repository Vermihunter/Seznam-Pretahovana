#pragma once

#include <training/dataset/training_sample.hpp>

#include <filesystem>
#include <map>
#include <span>
#include <vector>

namespace pretahovana::training {

struct ShardInfo {
    std::uint64_t samples;
    std::uint64_t bytes;
    std::uint32_t crc32;
};

// The manifest indexes one shard per game in ascending game ID order.
using ShardIndex = std::map<std::uint64_t, ShardInfo>;

template <class Geometry = CompetitionGeometry>
struct TrainingGame {
    GameMetadata<Geometry> metadata;
    std::vector<TrainingSample<Geometry>> samples;
};

// Stages a new dataset beside its destination. Destroying an unfinished writer discards it.
template <class Geometry = CompetitionGeometry>
class DatasetWriter {
public:
    explicit DatasetWriter(const std::filesystem::path& destination);
    ~DatasetWriter();
    DatasetWriter(const DatasetWriter&) = delete;
    DatasetWriter& operator=(const DatasetWriter&) = delete;

    // Write one game of finalized samples to staging and release its sample data.
    void add_game(const GameMetadata<Geometry>& game,
                  std::span<const TrainingSample<Geometry>> samples);
    // Atomically expose the manifest and all completed shards at the destination.
    void publish();

private:
    std::filesystem::path destination_;
    std::filesystem::path staging_;
    ShardIndex index_;
};

template <class Geometry = CompetitionGeometry>
class TrainingDataset {
public:
    // Open the manifest. Shards are read on demand.
    explicit TrainingDataset(const std::filesystem::path& directory);
    const ShardIndex& index() const {
        return index_;
    }

    // Verify and decode a single game, including its provenance and all policy/value targets.
    TrainingGame<Geometry> load_game(std::uint64_t game_id) const;

    // Read a published shard against an index entry pinned by a dataset or replay manifest.
    static TrainingGame<Geometry> load_shard(const std::filesystem::path& directory,
                                             std::uint64_t game_id, const ShardInfo& expected);

private:
    std::filesystem::path directory_;
    ShardIndex index_;
};

} // namespace pretahovana::training
