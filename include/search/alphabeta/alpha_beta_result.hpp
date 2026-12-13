#pragma once

#include <core/types.hpp>
#include <search/alphabeta/score_bound.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

namespace pretahovana {

// Records the score, bound, and work performed by a completed fixed-depth search.
struct AlphaBetaResult {
    int score;
    std::optional<Move> move; // Guaranteed optimal for an exact result.
    ScoreBound bound;
    std::uint64_t nodes_visited; // One per search call, including the root and leaves.
    std::uint64_t cutoffs;       // Nodes where reaching beta skipped at least one remaining move.
    int completed_depth; // Completed search horizon in plies, capped by the number of empty holes.
    std::chrono::steady_clock::duration elapsed;
    std::vector<Move> principal_variation; // Best line for an exact score.
};

// An interrupted search reports work performed, but has no move, score or bound.
struct AbortedSearch {
    std::uint64_t nodes_visited;
    std::uint64_t cutoffs;
    std::chrono::steady_clock::duration elapsed;
};

} // namespace pretahovana
