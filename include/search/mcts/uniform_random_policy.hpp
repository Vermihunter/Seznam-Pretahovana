#pragma once

#include <core/board/board.hpp>
#include <core/random_move.hpp>

namespace pretahovana {

// Sample a legal move from a nonterminal position using the caller's seeded generator.
struct UniformRandomPolicy {
    std::mt19937& rng;

    template <class Geometry>
    Move operator()(const Board<Geometry>& board, Side) const {
        return random_move(board.legal_moves(), rng).value();
    }
};

} // namespace pretahovana
