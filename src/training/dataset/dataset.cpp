#include "dataset_codec.hpp"
#include "dataset_files.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace pretahovana::training {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;
// Return the stable shard filename for a game ID.
fs::path shard_path(const fs::path& directory, std::uint64_t id) {
    return directory / (std::to_string(id) + ".cbor");
}

// Close the stream successfully before the caller publishes the staged file.
void write_bytes(const fs::path& path, const void* data, std::size_t count) {
    std::ofstream out;
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.open(path, std::ios::binary);
    out.write(static_cast<const char*>(data), count);
    out.close();
}

// Compute the CRC stored in the shard index.
std::uint32_t checksum(const std::vector<std::uint8_t>& bytes) {
    return static_cast<std::uint32_t>(crc32_z(0, bytes.data(), bytes.size()));
}

// Verify length and checksum before parsing the CBOR payload.
Json read_shard(const fs::path& path, const ShardInfo& info) {
    std::ifstream in;
    in.exceptions(std::ios::failbit | std::ios::badbit);
    in.open(path, std::ios::binary | std::ios::ate);
    if (in.tellg() != static_cast<std::streamoff>(info.bytes)) {
        throw std::runtime_error("Training shard length mismatch");
    }
    std::vector<std::uint8_t> bytes(info.bytes);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    if (checksum(bytes) != info.crc32) {
        throw std::runtime_error("Training shard checksum mismatch");
    }
    return Json::from_cbor(bytes);
}

} // namespace

// Write the ordered shard index with its schema and geometry.
void detail::write_manifest(const std::filesystem::path& path, int holes, const ShardIndex& index) {
    Json shards = Json::array();
    for (const auto& [id, info] : index) {
        shards.push_back({{"game_id", id},
                          {"samples", info.samples},
                          {"bytes", info.bytes},
                          {"crc32", info.crc32}});
    }
    const Json manifest = {{"format", detail::codec::format},
                           {"version", schema_version},
                           {"holes", holes},
                           {"shards", std::move(shards)}};
    const auto text = manifest.dump(2) + "\n";
    write_bytes(path, text.data(), text.size());
}

// Bind generation settings to a directory or verify its existing plan.
void detail::check_generation_plan(const std::filesystem::path& directory, unsigned games,
                                   std::uint32_t seed, int holes, const std::string& teacher,
                                   const SearchBudget& budget,
                                   const std::optional<std::string>& model) {
    Json plan = {{"version", 1},       {"holes", holes},
                 {"games", games},     {"seed", seed},
                 {"teacher", teacher}, {"budget", detail::codec::encode_budget(budget)}};
    if (model) {
        plan["model"] = *model;
    }
    const auto path = directory / "generation.json";
    if (fs::exists(path)) {
        if (Json::parse(std::ifstream(path)) != plan) {
            throw std::invalid_argument("Dataset was started with different generation settings");
        }
        return;
    }
    const auto partial = directory / ".generation.tmp";
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.path() != partial) {
            throw std::runtime_error("Generation requires a new or resumable directory");
        }
    }
    const auto text = plan.dump(2) + "\n";
    write_bytes(partial, text.data(), text.size());
    fs::rename(partial, path);
}

// Stage files beside the destination for an atomic directory rename.
template <class Geometry>
DatasetWriter<Geometry>::DatasetWriter(const std::filesystem::path& destination)
    : destination_(fs::absolute(destination)) {
    if (fs::exists(destination_)) {
        throw std::runtime_error("Training dataset destination already exists");
    }
    auto pattern = (destination_.parent_path() / ".pretahovana-training-XXXXXX").string();
    if (!mkdtemp(pattern.data())) {
        throw std::system_error(errno, std::generic_category(), "Stage training dataset");
    }
    staging_ = pattern;
}

// Remove any unpublished staging directory.
template <class Geometry>
DatasetWriter<Geometry>::~DatasetWriter() {
    std::error_code ignored;
    if (!staging_.empty()) {
        fs::remove_all(staging_, ignored);
    }
}

// Stage a finalized game and roll back its index entry on publication failure.
template <class Geometry>
void DatasetWriter<Geometry>::add_game(const GameMetadata<Geometry>& game,
                                       std::span<const TrainingSample<Geometry>> samples) {
    if (staging_.empty()) {
        throw std::logic_error("Training dataset already published");
    }
    if (index_.contains(game.game_id)) {
        throw std::invalid_argument("Duplicate training game ID");
    }
    if (samples.empty()) {
        throw std::invalid_argument("Training shard needs at least one sample");
    }
    const auto shard = detail::codec::encode_game(game, samples);
    const auto bytes = Json::to_cbor(shard);
    const auto partial = staging_ / ".partial";
    write_bytes(partial, bytes.data(), bytes.size());
    index_.emplace(game.game_id, ShardInfo{samples.size(), bytes.size(), checksum(bytes)});
    try {
        fs::rename(partial, shard_path(staging_, game.game_id));
    } catch (...) {
        index_.erase(game.game_id);
        throw;
    }
}

// Publish the indexed shards and manifest together.
template <class Geometry>
void DatasetWriter<Geometry>::publish() {
    if (staging_.empty()) {
        throw std::logic_error("Training dataset already published");
    }
    fs::remove(staging_ / ".partial"); // Discard any failed add_game write.
    detail::write_manifest(staging_ / "manifest.json", Geometry::board_size, index_);
    fs::rename(staging_, destination_);
    staging_.clear();
}

// Validate the manifest without loading game payloads.
template <class Geometry>
TrainingDataset<Geometry>::TrainingDataset(const fs::path& directory)
    : directory_(fs::absolute(directory)) {
    const auto manifest = Json::parse(std::ifstream(directory_ / "manifest.json"));
    index_ = detail::codec::decode_index(manifest, Geometry::board_size);
}

// Read a game using its indexed identity.
template <class Geometry>
TrainingGame<Geometry> TrainingDataset<Geometry>::load_game(std::uint64_t game_id) const {
    return load_shard(directory_, game_id, index_.at(game_id));
}

// Load and verify an indexed shard for a dataset or replay reader.
template <class Geometry>
TrainingGame<Geometry> TrainingDataset<Geometry>::load_shard(const fs::path& directory,
                                                             std::uint64_t game_id,
                                                             const ShardInfo& info) {
    const auto shard = read_shard(shard_path(directory, game_id), info);
    return detail::codec::decode_game<Geometry>(shard, game_id, info);
}

template class DatasetWriter<HexGeometry<1>>;
template class DatasetWriter<HexGeometry<2>>;
template class DatasetWriter<HexGeometry<3>>;
template class DatasetWriter<HexGeometry<4>>;
template class TrainingDataset<HexGeometry<1>>;
template class TrainingDataset<HexGeometry<2>>;
template class TrainingDataset<HexGeometry<3>>;
template class TrainingDataset<HexGeometry<4>>;

} // namespace pretahovana::training
