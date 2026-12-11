#pragma once

#include <core/uct_score.hpp>

#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace pretahovana {

// Follow UCT from root to the first terminal or expandable node, returning both endpoints.
// Equal scores keep child insertion order, so a seeded expansion order gives repeatable paths.
template<class Geometry>
void select_mcts_path(const MctsNodePool<Geometry>& tree, MctsNodeId root, double exploration_constant,
                      std::vector<MctsNodeId>& path) {
    path.clear();
    path.push_back(root);
    for (;;) {
        const auto& parent = tree.at(path.back());
        const Bitboard legal = parent.board.legal_moves();
        if (legal == 0 || (parent.unexpanded_moves & legal) != 0) return;

        std::optional<MctsNodeId> best_child;
        double best_score = -std::numeric_limits<double>::infinity();
        for (const MctsNodeId id : parent.children) {
            const auto& child = tree.at(id);
            const auto move = child.incoming_move;
            if (!move || move->hole >= Geometry::board_size || (legal & (Bitboard{1} << move->hole)) == 0) {
                continue;
            }

            const double score = uct_score(parent.visits, child, exploration_constant);
            if (score > best_score) {
                best_score = score;
                best_child = id;
            }
        }

        if (!best_child) throw std::logic_error("Fully expanded MCTS node has no legal child");
        path.push_back(*best_child);
    }
}

template<class Geometry>
std::vector<MctsNodeId> select_mcts_path(const MctsNodePool<Geometry>& tree, MctsNodeId root,
                                         double exploration_constant) {
    std::vector<MctsNodeId> path;
    select_mcts_path(tree, root, exploration_constant, path);
    return path;
}

} // namespace pretahovana
