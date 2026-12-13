#pragma once

#include <core/board/board.hpp>
#include <protocol/game.hpp>

#include <optional>

namespace pretahovana::protocol {

// A server position expressed in the engine's first/second-player convention.
struct Position {
    Board<> board;
    pretahovana::Side client_side;
    std::optional<pretahovana::Side> to_move; // Empty after completion or timeout.
    int ply;
};

// Convert a server snapshot, throwing std::invalid_argument if its fields disagree.
Position to_position(const Game& game);

} // namespace pretahovana::protocol
