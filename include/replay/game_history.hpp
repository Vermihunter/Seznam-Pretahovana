#pragma once
#include <protocol/game.hpp>

#include <array>
#include <istream>
#include <vector>

namespace pretahovana::replay {
struct GameHistory {
    protocol::Side you_are;
    std::array<protocol::Move, 4> opening;
    std::vector<protocol::Move> moves;
};

// Read the server-confirmed history through the saved ply. Throws std::invalid_argument
// for invalid input. Capture legality is checked separately during reconstruction.
GameHistory load_history(std::istream& input);
}
