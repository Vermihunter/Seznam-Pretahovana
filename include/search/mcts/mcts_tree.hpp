#pragma once

#include <search/mcts/mcts_node.hpp>

#include <algorithm>
#include <utility>

namespace pretahovana {

// Node IDs are local to one root. Preparing a new root compacts the retained subtree.
template <class Geometry>
struct MctsTree {
    MctsNodePool<Geometry> nodes;
    int max_depth{};

    // Return the number of retained nodes. A miss starts a new tree at the requested position.
    template <class ShouldStop>
    std::size_t prepare(Board<Geometry> board, Side side, std::uint64_t node_limit,
                        ShouldStop&& stop) {
        // A terminal root or zero-node budget cannot own a tree.
        if (!node_limit || board.is_terminal()) {
            *this = {};
            return 0;
        }

        if (!nodes.empty()) {
            const auto match = find_descendant(0, board, side, stop);
            if (match && retain(*match, node_limit, stop)) {
                return nodes.size();
            }
        }

        // A missing or unaffordable subtree starts over with one unvisited root.
        *this = {};
        nodes.emplace_back(0, board, side);
        return 0;
    }

private:
    // Follow only placements consistent with the observed board and verify the side and colors.
    template <class ShouldStop>
    std::optional<MctsNodeId> find_descendant(MctsNodeId id, const Board<Geometry>& board,
                                              Side side, ShouldStop& stop) const {
        if (stop()) {
            return std::nullopt;
        }

        const auto& node = nodes[id];
        const auto occupied = node.board.occupancy();
        if (occupied == board.occupancy()) {
            if (id != 0 && node.to_move == side &&
                node.board.first_stones() == board.first_stones() &&
                node.board.second_stones() == board.second_stones()) {
                return id;
            }

            return std::nullopt;
        }
        // Each move fills one hole. Only follow edges that could lead to the observed occupancy.
        if (occupied & ~board.occupancy()) {
            return std::nullopt;
        }

        const auto added = board.occupancy() & ~occupied;
        for (const auto child : node.children) {
            if (added & (Bitboard{1} << nodes[child].incoming_move->hole)) {
                if (auto match = find_descendant(child, board, side, stop)) {
                    return match;
                }
            }
        }
        return std::nullopt;
    }

    // Publish the compacted subtree only after all descendants fit within the limits.
    template <class ShouldStop>
    bool retain(MctsNodeId root, std::uint64_t node_limit, ShouldStop& stop) {
        MctsTree retained;
        // The index in this breadth-first list is also the new node ID.
        std::vector<MctsNodeId> order{root};
        const auto root_occupancy = nodes[root].board.occupancy();
        for (std::size_t id = 0; id < order.size(); ++id) {
            const auto& old = nodes[order[id]];
            if (stop() || order.size() + old.children.size() > node_limit) {
                return false;
            }

            // Preserve model predictions and completed visits when assigning new IDs.
            auto& copy = retained.nodes.emplace_back(id, old.board, old.to_move,
                                                     id == 0 ? std::nullopt : old.incoming_move);
            copy.prediction = old.prediction;
            copy.visits = old.visits;
            copy.value_sum = old.value_sum; // Still measured from this node's side to move.
            copy.unexpanded_moves = old.unexpanded_moves;

            // Queue children in their original order so score ties stay deterministic.
            copy.children.reserve(old.children.size());
            for (const auto child : old.children) {
                copy.children.push_back(order.size());
                order.push_back(child);
            }
            const int depth = std::popcount(old.board.occupancy() & ~root_occupancy);
            retained.max_depth = std::max(retained.max_depth, depth);
        }
        *this = std::move(retained);
        return true;
    }
};

} // namespace pretahovana
