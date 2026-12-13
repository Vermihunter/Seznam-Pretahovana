#pragma once

#include <core/random_move.hpp>
#include <search/mcts/mcts_node.hpp>

namespace pretahovana {

// Append the child of a legal, previously unexplored move.
template <class Geometry>
MctsNodeId append_mcts_child(MctsNodePool<Geometry>& tree, MctsNodeId parent_id, Move move) {
    auto& parent = tree.at(parent_id);
    auto board = parent.board;
    const Side next = board.play_unchecked(parent.to_move, move);
    const MctsNodeId child_id = tree.size();
    tree.emplace_back(child_id, board, next, move);

    // Publish the edge before consuming its move.
    try {
        parent.children.push_back(child_id);
    } catch (...) {
        tree.pop_back();
        throw;
    }
    parent.unexpanded_moves &= ~(Bitboard{1} << move.hole);
    return child_id;
}

// Expand one randomly chosen legal move for classical MCTS.
template <class Geometry>
std::optional<MctsNodeId> expand_mcts_node(MctsNodePool<Geometry>& tree, MctsNodeId parent_id,
                                           std::mt19937& rng) {
    const auto& parent = tree.at(parent_id);
    const auto move = random_move(parent.unexpanded_moves & parent.board.legal_moves(), rng);
    if (!move)
        return std::nullopt;
    return append_mcts_child(tree, parent_id, *move);
}

} // namespace pretahovana
