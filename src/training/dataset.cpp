#include "dataset_files.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <bitset>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>

namespace pretahovana::training {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;
constexpr auto format = "pretahovana-training";

template<class T>
T unsigned_field(const Json& number) {
    if (!number.is_number_unsigned() || number.get<std::uint64_t>() > std::numeric_limits<T>::max()) {
        throw std::runtime_error("Invalid unsigned integer in training dataset");
    }
    return number.get<T>();
}

template<class T>
Json optional_field(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

template<class T>
std::optional<T> optional_limit(const Json& value) {
    if (value.is_null()) return std::nullopt;
    return unsigned_field<T>(value);
}

Json encode_budget(const SearchBudget& budget) {
    return {{"simulations", optional_field(budget.simulations)}, {"nodes", optional_field(budget.nodes)},
            {"depth", optional_field(budget.depth)}, {"move_time_ms", optional_field(budget.move_time_ms)}};
}

SearchBudget decode_budget(const Json& budget) {
    return {.simulations = optional_limit<std::uint64_t>(budget.at("simulations")),
            .nodes = optional_limit<std::uint64_t>(budget.at("nodes")),
            .depth = optional_limit<unsigned>(budget.at("depth")),
            .move_time_ms = optional_limit<std::uint64_t>(budget.at("move_time_ms"))};
}

unsigned check_header(const Json& object, unsigned holes) {
    const auto version = unsigned_field<unsigned>(object.at("version"));
    if (object.at("format") != format || (version != 1 && version != schema_version) ||
        unsigned_field<unsigned>(object.at("holes")) != holes) {
        throw std::runtime_error("Incompatible training dataset format, version or geometry");
    }
    return version;
}

fs::path shard_path(const fs::path& directory, std::uint64_t id) {
    return directory / (std::to_string(id) + ".cbor");
}

void write_bytes(const fs::path& path, const void* data, std::size_t count) {
    std::ofstream out;
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.open(path, std::ios::binary);
    out.write(static_cast<const char*>(data), count);
    out.close();
}

std::uint32_t checksum(const std::vector<std::uint8_t>& bytes) {
    return static_cast<std::uint32_t>(crc32_z(0, bytes.data(), bytes.size()));
}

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
    if (checksum(bytes) != info.crc32) throw std::runtime_error("Training shard checksum mismatch");
    return Json::from_cbor(bytes);
}

template<class Geometry>
void check_sample(const TrainingSample<Geometry>& sample, std::uint64_t game_id,
                  std::bitset<Geometry::board_size>& seen_plies) {
    sample.validate();
    if (!sample.value || sample.game_id != game_id || seen_plies.test(sample.ply)) {
        throw std::invalid_argument("Expected a finalized sample with matching game ID and unique ply");
    }
    seen_plies.set(sample.ply);
}

// Decoding must preserve the float32 target exactly, including values close to zero.
float target_value(const Json& field) {
    if (!field.is_number()) throw std::runtime_error("Training target must be numeric");
    const double value = field.get<double>();
    if (!(value >= -1.0 && value <= 1.0) || static_cast<float>(value) != value) {
        throw std::runtime_error("Invalid float32 training target");
    }
    return static_cast<float>(value);
}

template<class Geometry>
TrainingSample<Geometry> decode_sample(const Json& row, std::uint64_t game_id, unsigned version) {
    const unsigned fields = version == 1 ? 6 : 7;
    if (!row.is_array() || row.size() != fields) throw std::runtime_error("Invalid training sample layout");
    TrainingSample<Geometry> sample;
    sample.game_id = game_id;
    sample.ply = unsigned_field<std::uint8_t>(row.at(0));
    const auto side = unsigned_field<unsigned>(row.at(1));
    if (side > 1) throw std::runtime_error("Invalid training sample side");
    sample.to_move = side == 0 ? Side::first : Side::second;
    sample.own = unsigned_field<Bitboard>(row.at(2));
    sample.opponent = unsigned_field<Bitboard>(row.at(3));
    const auto& policy = row.at(4);
    if (!policy.is_array() || policy.size() != sample.policy.size()) {
        throw std::runtime_error("Invalid training policy length");
    }
    for (std::size_t i = 0; i < policy.size(); ++i) sample.policy[i] = target_value(policy.at(i));
    sample.value = target_value(row.at(5));
    if (version >= 2) sample.policy_simulations = optional_limit<std::uint64_t>(row.at(6));
    return sample;
}
} // namespace

void detail::write_manifest(const fs::path& path, int holes, const ShardIndex& index) {
    Json shards = Json::array();
    for (const auto& [id, info] : index) {
        shards.push_back({{"game_id", id}, {"samples", info.samples}, {"bytes", info.bytes}, {"crc32", info.crc32}});
    }
    const Json manifest = {{"format", format}, {"version", schema_version}, {"holes", holes},
                           {"shards", std::move(shards)}};
    const auto text = manifest.dump(2) + "\n";
    write_bytes(path, text.data(), text.size());
}

void detail::check_generation_plan(const fs::path& directory, unsigned games, std::uint32_t seed,
                                   int holes, const std::string& teacher, const SearchBudget& budget,
                                   const std::optional<std::string>& model) {
    Json plan = {{"version", 1}, {"holes", holes}, {"games", games}, {"seed", seed},
                       {"teacher", teacher}, {"budget", encode_budget(budget)}};
    if (model) plan["model"] = *model;
    const auto path = directory / "generation.json";
    if (fs::exists(path)) {
        if (Json::parse(std::ifstream(path)) != plan) {
            throw std::invalid_argument("Dataset was started with different generation settings");
        }
        return;
    }
    const auto partial = directory / ".generation.tmp";
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.path() != partial) throw std::runtime_error("Generation requires a new or resumable directory");
    }
    const auto text = plan.dump(2) + "\n";
    write_bytes(partial, text.data(), text.size());
    fs::rename(partial, path);
}

template<class Geometry>
DatasetWriter<Geometry>::DatasetWriter(const fs::path& destination) : destination_(fs::absolute(destination)) {
    if (fs::exists(destination_)) throw std::runtime_error("Training dataset destination already exists");
    auto pattern = (destination_.parent_path() / ".pretahovana-training-XXXXXX").string();
    if (!mkdtemp(pattern.data())) throw std::system_error(errno, std::generic_category(), "Stage training dataset");
    staging_ = pattern;
}

template<class Geometry>
DatasetWriter<Geometry>::~DatasetWriter() {
    std::error_code ignored;
    if (!staging_.empty()) fs::remove_all(staging_, ignored);
}

template<class Geometry>
void DatasetWriter<Geometry>::add_game(const GameMetadata<Geometry>& game,
                                       std::span<const TrainingSample<Geometry>> samples) {
    if (staging_.empty()) throw std::logic_error("Training dataset already published");
    if (index_.contains(game.game_id)) throw std::invalid_argument("Duplicate training game ID");
    if (samples.empty()) throw std::invalid_argument("Training shard needs at least one sample");
    Json rows = Json::array();
    std::bitset<Geometry::board_size> plies;
    for (const auto& sample : samples) {
        check_sample(sample, game.game_id, plies);
        rows.push_back(Json::array({sample.ply, sample.to_move == Side::first ? 0u : 1u, sample.own,
                                   sample.opponent, sample.policy, *sample.value, optional_field(sample.policy_simulations)}));
    }
    const Json shard = {{"format", format}, {"version", schema_version}, {"holes", Geometry::board_size},
                        {"game_id", game.game_id}, {"opening_group", game.opening_group}, {"seed", game.seed},
                        {"teacher", game.teacher}, {"model", optional_field(game.model)},
                        {"budget", encode_budget(game.budget)}, {"samples", std::move(rows)}};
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

template<class Geometry>
void DatasetWriter<Geometry>::publish() {
    if (staging_.empty()) throw std::logic_error("Training dataset already published");
    fs::remove(staging_ / ".partial"); // Discard any failed add_game write.
    detail::write_manifest(staging_ / "manifest.json", Geometry::board_size, index_);
    fs::rename(staging_, destination_);
    staging_.clear();
}

template<class Geometry>
TrainingDataset<Geometry>::TrainingDataset(const fs::path& directory) : directory_(fs::absolute(directory)) {
    const auto manifest = Json::parse(std::ifstream(directory_ / "manifest.json"));
    check_header(manifest, Geometry::board_size);
    const auto& shards = manifest.at("shards");
    if (!shards.is_array()) throw std::runtime_error("Invalid training shard index");
    for (const auto& shard : shards) {
        const auto id = unsigned_field<std::uint64_t>(shard.at("game_id"));
        const ShardInfo info{unsigned_field<std::uint64_t>(shard.at("samples")),
                             unsigned_field<std::uint64_t>(shard.at("bytes")),
                             unsigned_field<std::uint32_t>(shard.at("crc32"))};
        if (!info.samples || info.samples > Geometry::board_size || !info.bytes || !index_.emplace(id, info).second) {
            throw std::runtime_error("Invalid training shard index entry");
        }
    }
}

template<class Geometry>
TrainingGame<Geometry> TrainingDataset<Geometry>::load_game(std::uint64_t game_id) const {
    return load_shard(directory_, game_id, index_.at(game_id));
}

template<class Geometry>
TrainingGame<Geometry> TrainingDataset<Geometry>::load_shard(const fs::path& directory, std::uint64_t game_id,
                                                            const ShardInfo& info) {
    const auto shard = read_shard(shard_path(directory, game_id), info);
    const auto version = check_header(shard, Geometry::board_size);
    if (unsigned_field<std::uint64_t>(shard.at("game_id")) != game_id) {
        throw std::runtime_error("Training shard game ID mismatch");
    }
    TrainingGame<Geometry> game;
    auto& metadata = game.metadata;
    metadata.game_id = game_id;
    metadata.opening_group = unsigned_field<std::uint64_t>(shard.at("opening_group"));
    metadata.seed = unsigned_field<std::uint64_t>(shard.at("seed"));
    metadata.teacher = shard.at("teacher").get<std::string>();
    if (!shard.at("model").is_null()) metadata.model = shard.at("model").get<std::string>();
    metadata.budget = decode_budget(shard.at("budget"));

    const auto& rows = shard.at("samples");
    if (!rows.is_array() || rows.size() != info.samples) throw std::runtime_error("Training sample count mismatch");
    std::bitset<Geometry::board_size> plies;
    for (const auto& row : rows) {
        auto sample = decode_sample<Geometry>(row, game_id, version);
        check_sample(sample, game_id, plies);
        game.samples.push_back(std::move(sample));
    }
    return game;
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
