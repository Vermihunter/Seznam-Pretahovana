#pragma once

#include <players/classical/random_player.hpp>

#include <array>
#include <cstdint>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
struct Opening {
    std::array<Move, 4> moves{};
    Board<Geometry> board;
};

// Play the server's four alternating opening moves. First plays again after the opening.
template<class Geometry = CompetitionGeometry>
Opening<Geometry> generate_opening(std::uint32_t seed) {
    Opening<Geometry> opening;
    RandomPlayer<Geometry> player(seed);
    Side side = Side::first;
    for (Move& move : opening.moves) {
        move = player.choose_move(opening.board, side, {}).move.value();
        side = opening.board.play_unchecked(side, move);
    }
    return opening;
}

} // namespace pretahovana
