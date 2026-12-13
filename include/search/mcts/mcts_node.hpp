#pragma once

#include <core/board/board.hpp>
#include <neural/inference/policy_value_prediction.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace pretahovana {

// Index into the tree's node storage. Appending nodes keeps existing IDs valid.
using MctsNodeId = std::size_t;

template <class Geometry = CompetitionGeometry>
struct MctsNode {
    MctsNode(MctsNodeId id, Board<Geometry> board, Side to_move,
             std::optional<Move> incoming_move = std::nullopt)
        : id(id), board(board), to_move(to_move), incoming_move(incoming_move),
          unexpanded_moves(board.legal_moves()) {}

    const MctsNodeId id;
    const Board<Geometry> board;
    const Side to_move;
    const std::optional<Move> incoming_move; // Empty at the root.

    std::vector<MctsNodeId> children;
    Bitboard unexpanded_moves; // Legal moves that do not yet have a child.

    // Allocated only for nonterminal nodes evaluated by the frozen network.
    std::shared_ptr<const PolicyValuePrediction<Geometry>> prediction;

    std::uint64_t visits{};
    double value_sum{}; // Sum of normalized rewards, each in [-1, 1], for the side to move.

    // Zero until visited. A parent negates the child's mean to score it from its own side.
    double mean_value() const {
        return visits == 0 ? 0.0 : value_sum / static_cast<double>(visits);
    }

    // Uniform over all legal actions, including those that already have a child.
    double action_prior(Move move) const {
        const Bitboard legal = board.legal_moves();
        if (move.hole >= Geometry::board_size || (legal & (Bitboard{1} << move.hole)) == 0) {
            return 0.0;
        }
        return 1.0 / std::popcount(legal);
    }
};

// Nodes grow in blocks. IDs and node references survive appends and expire on reroot or reset.
template <class Geometry = CompetitionGeometry>
using MctsNodePool = std::deque<MctsNode<Geometry>>;

} // namespace pretahovana
