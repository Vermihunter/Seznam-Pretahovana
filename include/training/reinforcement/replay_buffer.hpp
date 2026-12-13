#pragma once

#include <training/dataset/dataset_split.hpp>
#include <training/run_lock.hpp>

#include <array>
#include <random>
#include <set>

namespace pretahovana::training {

struct ReplayOptions {
    std::size_t capacity{}; // Maximum active positions.
    std::uint32_t seed = 42;
};

// Relative draw weights for nonempty pools. Zero excludes a pool.
struct ReplayMix {
    double teacher = 1;
    double latest = 1;
    double older = 1;
};

// One owner per replay directory. Published dataset shards remain at their original paths.
template <class Geometry = CompetitionGeometry>
class ReplayBuffer {
public:
    // Supply options to create a buffer. Reopening restores its manifest and sampling state.
    explicit ReplayBuffer(const std::filesystem::path& directory,
                          std::optional<ReplayOptions> options = {});

    // Add unseen training games. The generation number groups self-play games across sources.
    std::size_t ingest(const DatasetSplit<Geometry>& split, std::uint64_t generation);
    // New self-play games inherit existing held-out openings. All other new openings can enter training.
    std::size_t ingest_self_play(const std::filesystem::path& dataset, std::uint64_t generation);
    // Read the published training history without taking the writer lock, e.g. during evaluation.
    static std::set<std::uint64_t> training_openings(const std::filesystem::path& directory);
    std::size_t size() const;

    // Draw with replacement, optionally applying a random board symmetry to each position.
    std::vector<TrainingSample<Geometry>> sample_batch(std::size_t count, const ReplayMix& mix = {},
                                                       bool augment = true);

    // Use a phase-local generator when the caller checkpoints or retries a whole training phase.
    std::vector<TrainingSample<Geometry>> sample_batch(std::size_t count, const ReplayMix& mix,
                                                       bool augment, std::mt19937_64& rng) const;

private:
    struct Game {
        std::filesystem::path source;
        std::uint64_t id;
        std::uint64_t opening;
        ShardInfo shard;
        bool training;
        bool self_play;
        std::uint64_t generation;
    };
    struct Row {
        std::size_t game;
        std::size_t sample;
    };
    using Pools = std::array<std::vector<Row>, 3>;

    std::size_t ingest_split(const DatasetSplit<Geometry>& split, std::uint64_t generation,
                             bool inherit_holdouts);
    Pools active_rows(const std::vector<Game>& games) const;
    void save_index(const std::vector<Game>& games) const;

    std::filesystem::path directory_;
    RunLock lock_;
    ReplayOptions options_{};
    std::vector<Game> games_;
    Pools pools_;
    std::mt19937_64 rng_;
};

} // namespace pretahovana::training
