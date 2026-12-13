#pragma once

#include <training/dataset/dataset.hpp>

#include <nlohmann/json_fwd.hpp>

namespace pretahovana::training {

enum class Partition { train, validation, test };

struct SplitOptions {
    std::uint32_t seed = 42;
    unsigned validation_percent = 10;
    unsigned test_percent = 10;
};

template <class Geometry>
struct SplitGame {
    std::size_t source;
    GameMetadata<Geometry> metadata;
    Partition partition;
};

// Index verified shards from one or more teacher datasets. Keep only game metadata in memory.
template <class Geometry = CompetitionGeometry>
class DatasetSplit {
public:
    DatasetSplit(std::vector<std::filesystem::path> sources, SplitOptions options = {});

    const auto& sources() const {
        return sources_;
    }
    const auto& games() const {
        return games_;
    }
    SplitOptions options() const {
        return options_;
    }

    // Decode one game's samples using its recorded source and checksum.
    TrainingGame<Geometry> load_game(std::size_t game_index) const;

    const ShardInfo& shard_info(std::size_t game_index) const {
        const auto& game = games_.at(game_index);
        return datasets_[game.source].index().at(game.metadata.game_id);
    }

    // Record the inputs and assignments, or reopen them and verify that the split is identical.
    nlohmann::json manifest() const;
    static DatasetSplit from_manifest(const nlohmann::json& manifest);

private:
    SplitOptions options_;
    std::vector<std::filesystem::path> sources_;
    std::vector<TrainingDataset<Geometry>> datasets_;
    std::vector<SplitGame<Geometry>> games_;
};

} // namespace pretahovana::training
