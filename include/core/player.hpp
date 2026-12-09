#pragma once

#include <core/board.hpp>

#include <chrono>
#include <cstdint>
#include <optional>

namespace pretahovana {

struct SearchLimits {
    // Absolute stop time. The default allows an untimed local search.
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
};

struct SearchResult {
    std::optional<Move> move; // Empty if the board has no legal moves.
    std::uint64_t nodes_visited{};
    std::chrono::steady_clock::duration elapsed{};
};

template<class Geometry = CompetitionGeometry>
class IPlayer {
public:
    virtual ~IPlayer() = default;

    // Choose a legal move for side within the search limits, leaving board unchanged.
    virtual SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) = 0;
};

} // namespace pretahovana
