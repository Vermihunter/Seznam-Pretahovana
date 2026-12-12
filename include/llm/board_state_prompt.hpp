#pragma once

#include <core/board.hpp>
#include <llm/inference_request.hpp>

#include <bit>
#include <vector>

namespace pretahovana::llm {

// Describe the position from the player's perspective. Board owns the validated
// occupancy, so the ply and legal holes always describe the same position.
template<int Radius>
PromptMessage board_state_prompt(const Board<HexGeometry<Radius>>& board, Side perspective) {
    const auto indices = [](Bitboard mask) {
        std::vector<int> holes;
        while (mask != 0) {
            holes.push_back(std::countr_zero(mask));
            mask &= mask - 1;
        }
        return holes;
    };

    const bool first = perspective == Side::first;
    const nlohmann::json state = {
        {"geometry", {{"shape", "hexagon"}, {"radius", Radius}, {"holes", HexGeometry<Radius>::board_size}}},
        {"you_are", first ? "first" : "second"},
        {"ply", std::popcount(board.occupancy())},
        {"friendly", indices(first ? board.first_stones() : board.second_stones())},
        {"enemy", indices(first ? board.second_stones() : board.first_stones())},
        {"legal_moves", indices(board.legal_moves())},
    };
    return {Role::user, state.dump()};
}

} // namespace pretahovana::llm
