#pragma once

#include <search/alphabeta/position_key.hpp>
#include <search/alphabeta/score_bound.hpp>

#include <optional>

namespace pretahovana {

// Search information retained for one position at the given depth in plies.
struct TranspositionEntry {
    PositionKey key;
    int depth;
    ScoreBound bound;
    int score;
    std::optional<Move> best_move;
};

} // namespace pretahovana
