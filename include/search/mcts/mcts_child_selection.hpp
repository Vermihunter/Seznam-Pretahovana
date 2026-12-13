#pragma once

#include <search/mcts/mcts_node.hpp>

#include <limits>

namespace pretahovana::detail {

// Keep the winning score so PUCT can also compare unexplored actions.
struct ScoredMctsChild {
    std::optional<MctsNodeId> id;
    double score = -std::numeric_limits<double>::infinity();
};

// A strict comparison preserves child insertion order on ties for both UCT and PUCT.
template <class Geometry, class Score>
ScoredMctsChild highest_scoring_child(const MctsNode<Geometry>& parent, Score score_child) {
    ScoredMctsChild best;
    for (const auto id : parent.children) {
        const double score = score_child(id);
        if (score > best.score) {
            best = {id, score};
        }
    }

    return best;
}

} // namespace pretahovana::detail
