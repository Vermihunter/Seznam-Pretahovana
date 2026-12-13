#pragma once

#include <core/board/board.hpp>
#include <llm/inference_request.hpp>
#include <llm/prompt/hole_indices.hpp>

#include <bit>

namespace pretahovana::llm {

// Describe the position from the player's perspective. Board owns the validated
// occupancy, so the ply and legal holes always describe the same position.
template <int Radius>
PromptMessage board_state_prompt(const Board<HexGeometry<Radius>>& board, Side perspective) {
    const bool first = perspective == Side::first;
    const nlohmann::json state = {
        {"geometry",
         {{"shape", "hexagon"}, {"radius", Radius}, {"holes", HexGeometry<Radius>::board_size}}},
        {"you_are", first ? "first" : "second"},
        {"ply", std::popcount(board.occupancy())},
        {"friendly", hole_indices(first ? board.first_stones() : board.second_stones())},
        {"enemy", hole_indices(first ? board.second_stones() : board.first_stones())},
        {"legal_moves", hole_indices(board.legal_moves())},
    };
    return {Role::user, state.dump()};
}

} // namespace pretahovana::llm
