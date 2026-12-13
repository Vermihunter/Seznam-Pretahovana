#pragma once

#include <core/types.hpp>

#include <vector>

namespace pretahovana::detail {

// Holds the best line, move-ordering storage, and recent quiet cutoffs reused at one depth.
struct SearchPly {
    std::vector<Move> line;
    std::vector<Bitboard> policy_groups; // Reuse storage between sibling nodes.
    Bitboard latest_killer{};
    Bitboard previous_killer{};

    // Replace this ply's best line with the chosen move followed by the child's continuation.
    void set_line(Move move, const std::vector<Move>& continuation) {
        line.assign(1, move);
        line.insert(line.end(), continuation.begin(), continuation.end());
    }

    // Keep the two most recent distinct quiet cutoff moves for ordering siblings.
    void remember_cutoff(Bitboard move) {
        // Keep the older cutoff available when the same move succeeds again.
        if (move == latest_killer) {
            return;
        }
        previous_killer = latest_killer;
        latest_killer = move;
    }
};

} // namespace pretahovana::detail
