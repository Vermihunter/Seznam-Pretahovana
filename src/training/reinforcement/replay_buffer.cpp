#include <training/dataset/symmetry_augmentation.hpp>
#include <training/reinforcement/json_file.hpp>
#include <training/reinforcement/replay_buffer.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <locale>
#include <set>
#include <sstream>
#include <tuple>

namespace pretahovana::training {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;
constexpr auto format = "pretahovana-replay";
enum PoolIndex { teacher_pool, latest_pool, older_pool };

// Publish the engine state after a successful sampling operation.
void save_rng(const fs::path& path, const std::mt19937_64& rng) {
    std::ostringstream state;
    state.imbue(std::locale::classic());
    state << rng;
    publish_text(path, state.str());
}

// Restore the sampling sequence in the locale used by the writer.
std::mt19937_64 load_rng(const fs::path& path) {
    std::ifstream in(path);
    in.imbue(std::locale::classic());
    std::mt19937_64 rng;
    if (!(in >> rng)) {
        throw std::runtime_error("Missing or invalid replay sampling state");
    }
    return rng;
}

// Require the unsigned representation used by the replay index.
std::uint64_t unsigned_number(const Json& value) {
    if (!value.is_number_unsigned()) {
        throw std::runtime_error("Invalid unsigned integer in replay index");
    }
    return value.get<std::uint64_t>();
}

// Check the replay format, geometry and game-list shape before reading entries.
Json read_index(const fs::path& path, int holes) {
    auto manifest = Json::parse(std::ifstream(path));
    if (manifest.at("format") != format || manifest.at("version") != 1 ||
        manifest.at("holes") != holes) {
        throw std::runtime_error("Incompatible replay buffer");
    }
    if (!manifest.at("games").is_array()) {
        throw std::runtime_error("Invalid replay game index");
    }
    return manifest;
}

// A group held out by one generation cannot be used for training by another.
void record_partition(std::map<std::uint64_t, bool>& openings, std::uint64_t group, bool training) {
    auto [it, inserted] = openings.emplace(group, training);
    if (!inserted && it->second != training) {
        throw std::invalid_argument("Conflicting replay partition for opening " +
                                    std::to_string(group));
    }
}
} // namespace

// Open the locked replay window or initialize its index and sampling state.
template <class Geometry>
ReplayBuffer<Geometry>::ReplayBuffer(const fs::path& directory,
                                     std::optional<ReplayOptions> options)
    : directory_(fs::absolute(directory)), lock_(directory_) {
    const auto index = directory_ / "replay.json";
    const auto rng_file = directory_ / "sampling.rng";
    if (!fs::exists(index)) {
        if (!options || !options->capacity) {
            throw std::invalid_argument("New replay buffer needs positive capacity");
        }
        options_ = *options;
        rng_.seed(options_.seed);
        // A crash before publishing the first index may leave the initial RNG on disk.
        if (fs::exists(rng_file) && load_rng(rng_file) != rng_) {
            throw std::runtime_error("Missing replay index for existing sampling state");
        }
        save_rng(rng_file, rng_);
        save_index({});
        return;
    }

    const Json manifest = read_index(index, Geometry::board_size);
    const auto seed = unsigned_number(manifest.at("seed"));
    options_.capacity = unsigned_number(manifest.at("capacity"));
    if (!options_.capacity || seed > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("Invalid replay settings");
    }
    options_.seed = static_cast<std::uint32_t>(seed);
    if (options && (options->capacity != options_.capacity || options->seed != options_.seed)) {
        throw std::invalid_argument("Replay settings differ from saved buffer");
    }

    std::map<std::uint64_t, bool> openings;
    std::set<std::pair<fs::path, std::uint64_t>> identities;
    const auto& entries = manifest.at("games");
    for (const auto& entry : entries) {
        const auto crc = unsigned_number(entry.at("crc32"));
        if (crc > UINT32_MAX) {
            throw std::runtime_error("Invalid replay checksum");
        }
        Game game{.source = entry.at("source").get<fs::path>(),
                  .id = unsigned_number(entry.at("game_id")),
                  .opening = unsigned_number(entry.at("opening_group")),
                  .shard = {unsigned_number(entry.at("samples")),
                            unsigned_number(entry.at("bytes")), static_cast<std::uint32_t>(crc)},
                  .training = entry.at("training").get<bool>(),
                  .self_play = entry.at("self_play").get<bool>(),
                  .generation = unsigned_number(entry.at("generation"))};
        if (!game.source.is_absolute() || !game.shard.bytes || !game.shard.samples ||
            game.shard.samples > Geometry::board_size) {
            throw std::runtime_error("Invalid replay shard entry");
        }
        if (game.training && game.shard.samples != Geometry::board_size - 4) {
            throw std::runtime_error("Incomplete game in replay index");
        }
        if (!identities.emplace(game.source, game.id).second) {
            throw std::runtime_error("Duplicate replay game");
        }
        record_partition(openings, game.opening, game.training);
        games_.push_back(std::move(game));
    }
    pools_ = active_rows(games_);
    rng_ = load_rng(rng_file);
}

// Publish replay provenance and window settings in one record.
template <class Geometry>
void ReplayBuffer<Geometry>::save_index(const std::vector<Game>& games) const {
    auto entries = Json::array();
    for (const auto& game : games) {
        entries.push_back({{"source", game.source},
                           {"game_id", game.id},
                           {"opening_group", game.opening},
                           {"samples", game.shard.samples},
                           {"bytes", game.shard.bytes},
                           {"crc32", game.shard.crc32},
                           {"training", game.training},
                           {"self_play", game.self_play},
                           {"generation", game.generation}});
    }
    const Json manifest = {{"format", format},
                           {"version", 1},
                           {"holes", Geometry::board_size},
                           {"capacity", options_.capacity},
                           {"seed", options_.seed},
                           {"games", std::move(entries)}};
    publish_text(directory_ / "replay.json", manifest.dump());
}

// Build the bounded window and group its rows by replay source.
template <class Geometry>
auto ReplayBuffer<Geometry>::active_rows(const std::vector<Game>& games) const -> Pools {
    std::uint64_t latest = 0;
    for (const auto& game : games) {
        if (game.training && game.self_play) {
            latest = std::max(latest, game.generation);
        }
    }
    Pools pools;
    auto remaining = options_.capacity;
    for (auto i = games.size(); i > 0 && remaining; --i) {
        const auto& game = games[i - 1];
        if (!game.training) {
            continue;
        }
        const auto count = static_cast<std::size_t>(game.shard.samples);
        const auto keep = std::min(count, remaining);
        auto category = teacher_pool;
        if (game.self_play) {
            category = game.generation == latest ? latest_pool : older_pool;
        }
        auto& pool = pools[category];
        for (auto row = count - keep; row < count; ++row) {
            pool.push_back({i - 1, row});
        }
        remaining -= keep;
    }
    return pools;
}

// Read training openings for exclusion from evaluation fixtures.
template <class Geometry>
std::set<std::uint64_t> ReplayBuffer<Geometry>::training_openings(const fs::path& directory) {
    const Json manifest = read_index(directory / "replay.json", Geometry::board_size);
    std::set<std::uint64_t> openings;
    for (const auto& game : manifest.at("games")) {
        if (game.at("training").get<bool>()) {
            openings.insert(unsigned_number(game.at("opening_group")));
        }
    }
    return openings;
}

// Count active rows across all replay pools.
template <class Geometry>
std::size_t ReplayBuffer<Geometry>::size() const {
    return pools_[0].size() + pools_[1].size() + pools_[2].size();
}

// Import teacher games with their preassigned split.
template <class Geometry>
std::size_t ReplayBuffer<Geometry>::ingest(const DatasetSplit<Geometry>& split,
                                           std::uint64_t generation) {
    return ingest_split(split, generation, false);
}

// Apply known opening holdouts when adding generated games.
template <class Geometry>
std::size_t ReplayBuffer<Geometry>::ingest_self_play(const fs::path& dataset,
                                                     std::uint64_t generation) {
    DatasetSplit<Geometry> split({dataset}, {.validation_percent = 0, .test_percent = 0});
    return ingest_split(split, generation, true);
}

// Validate new entries before publishing and swapping the replay index.
template <class Geometry>
std::size_t ReplayBuffer<Geometry>::ingest_split(const DatasetSplit<Geometry>& split,
                                                 std::uint64_t generation, bool inherit_holdouts) {
    auto updated = games_;
    std::map<std::pair<fs::path, std::uint64_t>, std::size_t> seen;
    std::set<std::tuple<std::uint64_t, std::uint64_t, std::uint32_t>>
        fingerprints; // ID, shard length and CRC.
    std::map<std::uint64_t, bool> openings;
    for (std::size_t i = 0; i < updated.size(); ++i) {
        const auto& game = updated[i];
        seen.emplace(std::pair{game.source, game.id}, i);
        fingerprints.emplace(game.id, game.shard.bytes, game.shard.crc32);
        record_partition(openings, game.opening, game.training);
    }

    std::size_t added = 0;
    for (std::size_t i = 0; i < split.games().size(); ++i) {
        const auto& game = split.games()[i];
        const auto& meta = game.metadata;
        const auto& source = split.sources().at(game.source);
        const auto& shard = split.shard_info(i);
        bool training = game.partition == Partition::train;
        if (inherit_holdouts) {
            if (!meta.model) {
                throw std::invalid_argument("Self-play ingestion requires neural game metadata");
            }
            if (auto it = openings.find(meta.opening_group); it != openings.end()) {
                training = it->second;
            }
        }
        record_partition(openings, meta.opening_group, training);
        const auto identity = std::pair{source, meta.game_id};
        if (auto it = seen.find(identity); it != seen.end()) {
            const auto& previous = updated[it->second];
            if (previous.shard.crc32 != shard.crc32 || previous.shard.bytes != shard.bytes ||
                previous.shard.samples != shard.samples || previous.training != training) {
                throw std::runtime_error("Previously ingested game changed");
            }
            continue;
        }
        if (!fingerprints.emplace(meta.game_id, shard.bytes, shard.crc32).second) {
            continue;
        }
        seen.emplace(identity, updated.size());
        if (training) {
            const auto rows = split.load_game(i).samples;
            if (rows.size() != Geometry::board_size - 4 ||
                std::ranges::any_of(rows, [](const auto& row) { return row.ply < 4; })) {
                throw std::invalid_argument(
                    "Replay requires every post-opening position from a completed game");
            }
            ++added;
        }
        updated.push_back({source, meta.game_id, meta.opening_group, shard, training,
                           meta.model.has_value(), generation});
    }
    if (updated.size() != games_.size()) {
        auto pools = active_rows(updated);
        save_index(updated);
        games_.swap(updated);
        pools_.swap(pools);
    }
    return added;
}

// Draw a batch and persist the new sampling state after success.
template <class Geometry>
std::vector<TrainingSample<Geometry>>
ReplayBuffer<Geometry>::sample_batch(std::size_t count, const ReplayMix& mix, bool augment) {
    auto next_rng = rng_;
    auto batch = sample_batch(count, mix, augment, next_rng);
    save_rng(directory_ / "sampling.rng", next_rng);
    rng_ = next_rng;
    return batch;
}

// Use the caller's RNG to draw a reproducible batch from eligible pools.
template <class Geometry>
std::vector<TrainingSample<Geometry>>
ReplayBuffer<Geometry>::sample_batch(std::size_t count, const ReplayMix& mix, bool augment,
                                     std::mt19937_64& rng) const {
    if (!count) {
        throw std::invalid_argument("Replay batch size must be positive");
    }
    const std::array weights{mix.teacher, mix.latest, mix.older};
    std::vector<std::size_t> eligible;
    std::vector<double> active_weights;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        if (!std::isfinite(weights[i]) || weights[i] < 0) {
            throw std::invalid_argument("Invalid replay mixture weight");
        }
        if (!pools_[i].empty() && weights[i] > 0) {
            eligible.push_back(i);
            active_weights.push_back(weights[i]);
        }
    }
    if (eligible.empty()) {
        throw std::invalid_argument("Replay mixture has no eligible samples");
    }
    const double maximum = *std::max_element(active_weights.begin(), active_weights.end());
    for (auto& weight : active_weights) {
        weight /= maximum;
    }
    std::discrete_distribution<std::size_t> select_pool(active_weights.begin(),
                                                        active_weights.end());

    auto next_rng = rng;
    std::map<std::size_t, TrainingGame<Geometry>> loaded;
    std::vector<TrainingSample<Geometry>> batch;
    batch.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& pool = pools_[eligible[select_pool(next_rng)]];
        std::uniform_int_distribution<std::size_t> draw(0, pool.size() - 1);
        const auto row = pool[draw(next_rng)];
        auto [it, inserted] = loaded.try_emplace(row.game);
        if (inserted) {
            const auto& g = games_[row.game];
            it->second = TrainingDataset<Geometry>::load_shard(g.source, g.id, g.shard);
        }
        const auto& sample = it->second.samples.at(row.sample);
        batch.push_back(augment ? augment_sample(sample, next_rng) : sample);
    }
    rng = next_rng;
    return batch;
}

template class ReplayBuffer<HexGeometry<1>>;
template class ReplayBuffer<HexGeometry<2>>;
template class ReplayBuffer<HexGeometry<3>>;
template class ReplayBuffer<HexGeometry<4>>;

} // namespace pretahovana::training
