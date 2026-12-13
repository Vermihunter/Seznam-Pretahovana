#pragma once

#include <core/geometry/geometry.hpp>
#include <llm/inference_request.hpp>

#include <bit>
#include <sstream>
#include <string_view>

namespace pretahovana::llm {

inline constexpr std::string_view rules_prompt_version = "rules-v1";

// Build the system message for a geometry, using the same hole indices as Board::play.
template <class Geometry = CompetitionGeometry>
PromptMessage rules_prompt() {
    std::ostringstream text;
    text
        << "Přetahovaná " << rules_prompt_version << '\n'
        << "You play on a hexagonal board with " << Geometry::board_size << " holes. "
        << "Players alternate placing one stone of their own colour in any empty hole. Passing is forbidden.\n"
        << "After placing, check only enemy stones adjacent to the newly placed stone. "
        << "An enemy stone flips to your colour if its own neighbours contain at least three of your stones, "
        << "including the newly placed stone. Use the same threshold at edges and corners. "
        << "Determine all captures before flipping any stones. Flip them simultaneously. "
        << "Flipped stones cannot trigger further flips.\n"
        << "The game ends when the board is full. The player with more stones wins. "
        << "Maximize your final stone count, including in a loss.\n"
        << "Reply only with one JSON object. Its only field is \"move\", an integer from the current list of legal holes.\n"
        << "Holes are numbered from zero in row order. Each line gives the hole, its axial coordinates "
        << "(q,r), and the indices of all adjacent holes.\n";

    for (int hole = 0; hole < Geometry::board_size; ++hole) {
        const auto cell = Geometry::to_axial(hole).value();
        text << hole << " (" << cell.q << ',' << cell.r << ") ->";
        for (auto neighbours = Geometry::neighbour_masks[hole]; neighbours;
             neighbours &= neighbours - 1) {
            text << ' ' << std::countr_zero(neighbours);
        }
        text << '\n';
    }
    return {Role::system, text.str()};
}

} // namespace pretahovana::llm
