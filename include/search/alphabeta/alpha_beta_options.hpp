#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace pretahovana {

enum class RootTieBreak { lowest_hole, first_searched };

struct AlphaBetaOptions {
    int max_depth = 4;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    std::size_t table_bytes =
        1024 * 1024;         // Capacity per player search table. Zero disables caching.
    int endgame_empties = 0; // Extend search to the final move at or below this many empty holes.
    bool reuse_table_between_moves =
        false; // Retain search entries until the player starts a new game.

    void validate() const {
        if (max_depth < 1)
            throw std::invalid_argument("Search depth must be positive");
        if (endgame_empties < 0)
            throw std::invalid_argument("Endgame threshold must be nonnegative");
    }
};

} // namespace pretahovana
