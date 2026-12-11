#pragma once

#include <core/mcts_node.hpp>
#include <core/random_move.hpp>

namespace pretahovana {

// Append one randomly chosen, previously unexplored legal successor and return its ID.
// A terminal or fully expanded node has no such successor and leaves the tree unchanged.
template<class Geometry>
std::optional<MctsNodeId> expand_mcts_node(std::vector<MctsNode<Geometry>>& tree,
                                           MctsNodeId parent_id, std::mt19937& rng) {
    const auto& parent = tree.at(parent_id);
    const auto move = random_move(parent.unexpanded_moves & parent.board.legal_moves(), rng);
    if (!move) return std::nullopt;

    auto board = parent.board;
    const Side next = board.play_unchecked(parent.to_move, *move);
    const MctsNodeId child_id = tree.size();
    tree.emplace_back(child_id, board, next, *move);

    // Appending can relocate the parent. Publish the edge before consuming its move.
    auto& updated_parent = tree[parent_id];
    try {
        updated_parent.children.push_back(child_id);
    } catch (...) {
        tree.pop_back();
        throw;
    }
    updated_parent.unexpanded_moves &= ~(Bitboard{1} << move->hole);
    return child_id;
}

} // namespace pretahovana
