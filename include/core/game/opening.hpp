#pragma once

#include <core/board/board.hpp>
#include <core/random_move.hpp>

#include <array>
#include <cstdint>
#include <random>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
struct Opening {
    std::array<Move, 4> moves{};
    Board<Geometry> board;
};

// Play the server's four alternating opening moves. First plays again after the opening.
template <class Geometry = CompetitionGeometry>
Opening<Geometry> generate_opening(std::uint32_t seed) {
    Opening<Geometry> opening;
    std::mt19937 rng(seed);
    Side side = Side::first;
    for (Move& move : opening.moves) {
        move = random_move(opening.board.legal_moves(), rng).value();
        side = opening.board.play_unchecked(side, move);
    }
    return opening;
}

} // namespace pretahovana
