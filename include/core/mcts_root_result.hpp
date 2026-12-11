#pragma once

#include <core/mcts_node.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace pretahovana {

// Final move and completed child visits, indexed by board hole.
template<class Geometry>
struct MctsRootResult {
    std::optional<Move> move;
    std::uint64_t tree_nodes{}; // Allocated nodes, including any interrupted expansion.
    std::array<std::optional<std::uint64_t>, Geometry::board_size> visits{}; // Empty for illegal holes.

    // Fraction of child visits per hole. Unavailable until a child has a completed visit.
    std::optional<std::array<double, Geometry::board_size>> visit_distribution() const {
        std::uint64_t total = 0;
        for (const auto& count : visits) total += count.value_or(0);
        if (total == 0) return std::nullopt;

        std::array<double, Geometry::board_size> probabilities{};
        for (std::size_t hole = 0; hole < visits.size(); ++hole) {
            probabilities[hole] = static_cast<double>(visits[hole].value_or(0)) / total;
        }
        return probabilities;
    }
};

// Prepare zero visit counts and a legal fallback before starting search.
template<class Geometry>
MctsRootResult<Geometry> unvisited_mcts_root(const Board<Geometry>& board) {
    MctsRootResult<Geometry> result;
    const Bitboard legal = board.legal_moves();
    for (std::size_t hole = 0; hole < result.visits.size(); ++hole) {
        if (legal & (Bitboard{1} << hole)) {
            result.visits[hole] = 0;
            if (!result.move) result.move = Move{static_cast<std::uint8_t>(hole)};
        }
    }
    return result;
}

// Choose the most visited legal move. Ties (including all-zero counts) favor the lowest hole.
template<class Geometry>
MctsRootResult<Geometry> mcts_root_result(const std::vector<MctsNode<Geometry>>& tree, MctsNodeId root_id) {
    const auto& root = tree.at(root_id);
    auto result = unvisited_mcts_root(root.board);
    result.tree_nodes = tree.size();
    for (const auto id : root.children) {
        const auto& child = tree.at(id);
        const auto move = child.incoming_move;
        if (move && move->hole < result.visits.size() && result.visits[move->hole].has_value()) {
            result.visits[move->hole] = child.visits;
        }
    }

    std::uint64_t best_visits = 0;
    for (std::size_t hole = 0; hole < result.visits.size(); ++hole) {
        const auto count = result.visits[hole];
        if (count && *count > best_visits) {
            result.move = Move{static_cast<std::uint8_t>(hole)};
            best_visits = *count;
        }
    }
    return result;
}

} // namespace pretahovana
