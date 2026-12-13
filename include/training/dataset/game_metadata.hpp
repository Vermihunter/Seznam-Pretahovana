#pragma once

#include <core/geometry/geometry.hpp>
#include <training/dataset/search_budget.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace pretahovana::training {

inline constexpr std::uint16_t schema_version = 2;

// Stored once per game. Samples reference game_id, and games sharing an opening
// share opening_group so they can be assigned to the same dataset split.
template <class Geometry = CompetitionGeometry>
struct GameMetadata {
    static constexpr int hole_count = Geometry::board_size;
    std::uint64_t game_id{};
    std::uint64_t opening_group{};
    std::uint64_t seed{};

    std::string teacher{};              // Player or search configuration that produced the policy.
    std::optional<std::string> model{}; // Checkpoint identity for neural self-play.
    SearchBudget budget{};
};

} // namespace pretahovana::training
