#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>

namespace pretahovana {

struct AlphaBetaOptions {
    int max_depth = 4;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    std::size_t table_bytes = 1024 * 1024; // Per active move search. Zero disables caching.
    int endgame_empties = 0; // Extend search to the final move at or below this many empty holes.
};

} // namespace pretahovana
