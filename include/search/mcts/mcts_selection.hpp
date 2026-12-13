#pragma once

#include <search/mcts/mcts_child_selection.hpp>
#include <search/mcts/mcts_policies.hpp>
#include <search/mcts/uct_score.hpp>

#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace pretahovana {

// Follow the selection policy from root to the first terminal or expandable node.
// Equal scores keep child insertion order, so a seeded expansion order gives repeatable paths.
template <class Geometry>
void select_mcts_path(const MctsNodePool<Geometry>& tree, MctsNodeId root,
                      double exploration_constant, std::vector<MctsNodeId>& path,
                      const MctsPolicies<Geometry>& policies = {}) {
    path.clear();
    path.push_back(root);
    for (;;) {
        const auto& parent = tree.at(path.back());
        const Bitboard legal = parent.board.legal_moves();
        // A terminal or expandable node is the leaf for this iteration.
        if (legal == 0 || (parent.unexpanded_moves & legal) != 0) {
            return;
        }

        const auto priors = policies.priors_for_selection(parent);
        const auto best = detail::highest_scoring_child(parent, [&](MctsNodeId id) {
            const auto& child = tree.at(id);
            const auto move = child.incoming_move;
            if (!move || move->hole >= Geometry::board_size ||
                (legal & (Bitboard{1} << move->hole)) == 0) {
                return -std::numeric_limits<double>::infinity();
            }

            return policies.selection_score(parent, child, *move, exploration_constant, priors);
        });

        if (!best.id) {
            throw std::logic_error("Fully expanded MCTS node has no legal child");
        }

        path.push_back(*best.id);
    }
}

// Return an owned path when the caller has no reusable scratch storage.
template <class Geometry>
std::vector<MctsNodeId> select_mcts_path(const MctsNodePool<Geometry>& tree, MctsNodeId root,
                                         double exploration_constant) {
    std::vector<MctsNodeId> path;
    select_mcts_path(tree, root, exploration_constant, path);
    return path;
}

} // namespace pretahovana
