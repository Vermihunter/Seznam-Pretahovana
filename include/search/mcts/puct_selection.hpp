#pragma once

#include <search/mcts/mcts_child_selection.hpp>
#include <search/mcts/mcts_expansion.hpp>
#include <search/mcts/puct_score.hpp>

namespace pretahovana::detail {

// Compare existing children and unexplored moves with the same PUCT formula.
// Equal scores keep an existing child first, then the lowest unexplored hole.
template <class Geometry>
MctsNodeId select_or_expand_puct(MctsNodePool<Geometry>& tree, MctsNodeId id, double exploration,
                                 const std::array<double, Geometry::board_size>& priors) {
    const auto& parent = tree[id];
    // Score existing edges with the same priors used below for unexplored actions.
    const auto best_child = highest_scoring_child(parent, [&](MctsNodeId id) {
        const auto& child = tree[id];
        return puct_score(parent.visits, child, exploration, priors[child.incoming_move->hole]);
    });

    double best_score = best_child.score;
    std::optional<Move> best_new_move;
    for (auto holes = parent.unexpanded_moves; holes; holes &= holes - 1) {
        const auto hole = static_cast<std::uint8_t>(std::countr_zero(holes));
        const double score = puct_action_score(parent.visits, 0, 0.0, exploration, priors[hole]);
        if (score > best_score) {
            best_score = score;
            best_new_move = Move{hole};
        }
    }

    // Expand only when an unexplored action strictly beats the best existing edge.
    if (best_new_move) {
        return append_mcts_child(tree, id, *best_new_move);
    }

    return best_child.id.value();
}

} // namespace pretahovana::detail
