#pragma once

#include <training/dataset/dataset.hpp>

#include <nlohmann/json.hpp>

#include <bitset>
#include <limits>

namespace pretahovana::training::detail::codec {
using Json = nlohmann::json;
inline constexpr auto format = "pretahovana-training";

// Reject signed and out-of-range values before narrowing a stored integer.
template <class T>
T unsigned_field(const Json& number) {
    if (!number.is_number_unsigned() ||
        number.get<std::uint64_t>() > std::numeric_limits<T>::max()) {
        throw std::runtime_error("Invalid unsigned integer in training dataset");
    }
    return number.get<T>();
}

// Encode an absent target or metadata field as JSON null.
template <class T>
Json optional_field(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

// Preserve the distinction between an absent limit and a zero limit.
template <class T>
std::optional<T> optional_limit(const Json& value) {
    if (value.is_null()) {
        return std::nullopt;
    }
    return unsigned_field<T>(value);
}

// Encode all four optional teacher search limits.
inline Json encode_budget(const SearchBudget& budget) {
    return {{"simulations", optional_field(budget.simulations)},
            {"nodes", optional_field(budget.nodes)},
            {"depth", optional_field(budget.depth)},
            {"move_time_ms", optional_field(budget.move_time_ms)}};
}

// Reconstruct the search budget attached to a game.
inline SearchBudget decode_budget(const Json& budget) {
    return {.simulations = optional_limit<std::uint64_t>(budget.at("simulations")),
            .nodes = optional_limit<std::uint64_t>(budget.at("nodes")),
            .depth = optional_limit<unsigned>(budget.at("depth")),
            .move_time_ms = optional_limit<std::uint64_t>(budget.at("move_time_ms"))};
}

// Require a supported schema version and matching geometry.
inline unsigned check_header(const Json& object, unsigned holes) {
    const auto version = unsigned_field<unsigned>(object.at("version"));
    if (object.at("format") != format || (version != 1 && version != schema_version) ||
        unsigned_field<unsigned>(object.at("holes")) != holes) {
        throw std::runtime_error("Incompatible training dataset format, version or geometry");
    }
    return version;
}

// Require one finalized sample per ply with the expected game identity.
template <class Geometry>
void check_sample(const TrainingSample<Geometry>& sample, std::uint64_t game_id,
                  std::bitset<Geometry::board_size>& seen_plies) {
    sample.validate();
    if (!sample.value || sample.game_id != game_id || seen_plies.test(sample.ply)) {
        throw std::invalid_argument(
            "Expected a finalized sample with matching game ID and unique ply");
    }
    seen_plies.set(sample.ply);
}

// Decoding must preserve the float32 target exactly, including values close to zero.
inline float target_value(const Json& field) {
    if (!field.is_number()) {
        throw std::runtime_error("Training target must be numeric");
    }
    const double value = field.get<double>();
    if (!(value >= -1.0 && value <= 1.0) || static_cast<float>(value) != value) {
        throw std::runtime_error("Invalid float32 training target");
    }
    return static_cast<float>(value);
}

// Decode the row layout for its schema version, including v2 visit counts.
template <class Geometry>
TrainingSample<Geometry> decode_sample(const Json& row, std::uint64_t game_id, unsigned version) {
    const unsigned fields = version == 1 ? 6 : 7;
    if (!row.is_array() || row.size() != fields) {
        throw std::runtime_error("Invalid training sample layout");
    }
    TrainingSample<Geometry> sample;
    sample.game_id = game_id;
    sample.ply = unsigned_field<std::uint8_t>(row.at(0));
    const auto side = unsigned_field<unsigned>(row.at(1));
    if (side > 1) {
        throw std::runtime_error("Invalid training sample side");
    }
    sample.to_move = side == 0 ? Side::first : Side::second;
    sample.own = unsigned_field<Bitboard>(row.at(2));
    sample.opponent = unsigned_field<Bitboard>(row.at(3));
    const auto& policy = row.at(4);
    if (!policy.is_array() || policy.size() != sample.policy.size()) {
        throw std::runtime_error("Invalid training policy length");
    }
    // Keep the stored float targets bit-exact for training and replay.
    for (std::size_t i = 0; i < policy.size(); ++i) {
        sample.policy[i] = target_value(policy.at(i));
    }
    sample.value = target_value(row.at(5));
    if (version >= 2) {
        sample.policy_simulations = optional_limit<std::uint64_t>(row.at(6));
    }
    return sample;
}

// Encode a complete game using the current positional row layout.
template <class Geometry>
Json encode_game(const GameMetadata<Geometry>& game,
                 std::span<const TrainingSample<Geometry>> samples) {
    Json rows = Json::array();
    std::bitset<Geometry::board_size> plies;
    for (const auto& sample : samples) {
        check_sample(sample, game.game_id, plies);
        rows.push_back(Json::array({sample.ply, sample.to_move == Side::first ? 0u : 1u, sample.own,
                                    sample.opponent, sample.policy, *sample.value,
                                    optional_field(sample.policy_simulations)}));
    }

    return {{"format", format},
            {"version", schema_version},
            {"holes", Geometry::board_size},
            {"game_id", game.game_id},
            {"opening_group", game.opening_group},
            {"seed", game.seed},
            {"teacher", game.teacher},
            {"model", optional_field(game.model)},
            {"budget", encode_budget(game.budget)},
            {"samples", std::move(rows)}};
}

// Decode metadata and validate every row before returning a game to the dataset reader.
template <class Geometry>
TrainingGame<Geometry> decode_game(const Json& shard, std::uint64_t game_id,
                                   const ShardInfo& info) {
    const auto version = check_header(shard, Geometry::board_size);
    if (unsigned_field<std::uint64_t>(shard.at("game_id")) != game_id) {
        throw std::runtime_error("Training shard game ID mismatch");
    }

    // Metadata belongs to the game and is shared by all of its sample rows.
    TrainingGame<Geometry> game;
    auto& metadata = game.metadata;
    metadata.game_id = game_id;
    metadata.opening_group = unsigned_field<std::uint64_t>(shard.at("opening_group"));
    metadata.seed = unsigned_field<std::uint64_t>(shard.at("seed"));
    metadata.teacher = shard.at("teacher").get<std::string>();
    if (!shard.at("model").is_null()) {
        metadata.model = shard.at("model").get<std::string>();
    }
    metadata.budget = decode_budget(shard.at("budget"));

    const auto& rows = shard.at("samples");
    if (!rows.is_array() || rows.size() != info.samples) {
        throw std::runtime_error("Training sample count mismatch");
    }
    std::bitset<Geometry::board_size> plies;
    for (const auto& row : rows) {
        auto sample = decode_sample<Geometry>(row, game_id, version);
        check_sample(sample, game_id, plies);
        game.samples.push_back(std::move(sample));
    }
    return game;
}

// Decode the manifest once and reject duplicate or impossible shard entries.
inline ShardIndex decode_index(const Json& manifest, unsigned holes) {
    ShardIndex index;
    check_header(manifest, holes);
    const auto& shards = manifest.at("shards");
    if (!shards.is_array()) {
        throw std::runtime_error("Invalid training shard index");
    }
    for (const auto& shard : shards) {
        const auto id = unsigned_field<std::uint64_t>(shard.at("game_id"));
        const ShardInfo info{unsigned_field<std::uint64_t>(shard.at("samples")),
                             unsigned_field<std::uint64_t>(shard.at("bytes")),
                             unsigned_field<std::uint32_t>(shard.at("crc32"))};
        if (!info.samples || info.samples > holes || !info.bytes ||
            !index.emplace(id, info).second) {
            throw std::runtime_error("Invalid training shard index entry");
        }
    }

    return index;
}

} // namespace pretahovana::training::detail::codec
