#pragma once

#include <search/mcts/mcts_node.hpp>
#include <search/mcts/mcts_policy_target.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace pretahovana {

// Final move and completed child visits, indexed by board hole.
template <class Geometry>
struct MctsRootResult {
    std::optional<Move> move;
    std::uint64_t tree_nodes{}; // Allocated nodes, including any interrupted expansion.
    std::array<std::optional<std::uint64_t>, Geometry::board_size>
        visits{}; // Empty for illegal holes.

    // Normalize completed visits, including inherited ones. The selected move does not affect the target.
    std::optional<MctsPolicyTarget<Geometry>> policy_target() const {
        MctsPolicyTarget<Geometry> target;
        for (const auto& count : visits) {
            const auto n = count.value_or(0);
            if (n > std::numeric_limits<std::uint64_t>::max() - target.simulations)
                throw std::overflow_error("Root visit total exceeds uint64_t");
            target.simulations += n;
        }
        if (target.simulations == 0)
            return std::nullopt;
        for (std::size_t hole = 0; hole < visits.size(); ++hole) {
            target.probabilities[hole] =
                static_cast<double>(visits[hole].value_or(0)) / target.simulations;
        }
        return target;
    }

    std::optional<std::array<double, Geometry::board_size>> visit_distribution() const {
        if (const auto target = policy_target())
            return target->probabilities;
        return std::nullopt;
    }
};

// Prepare zero visit counts and a legal fallback before starting search.
template <class Geometry>
MctsRootResult<Geometry> unvisited_mcts_root(const Board<Geometry>& board) {
    MctsRootResult<Geometry> result;
    const Bitboard legal = board.legal_moves();
    for (std::size_t hole = 0; hole < result.visits.size(); ++hole) {
        if (legal & (Bitboard{1} << hole)) {
            result.visits[hole] = 0;
            if (!result.move)
                result.move = Move{static_cast<std::uint8_t>(hole)};
        }
    }
    return result;
}

// Choose the most visited legal move. Ties (including all-zero counts) favor the lowest hole.
template <class Geometry>
MctsRootResult<Geometry> mcts_root_result(const MctsNodePool<Geometry>& tree, MctsNodeId root_id) {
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
