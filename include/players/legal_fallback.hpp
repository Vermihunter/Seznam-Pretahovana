#pragma once

#include <core/types.hpp>

#include <bit>
#include <optional>

namespace pretahovana {

// Use the lowest legal hole when a player has no usable prediction.
constexpr std::optional<Move> lowest_legal_move(Bitboard legal) {
    if (!legal) {
        return std::nullopt;
    }

    return Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
}

} // namespace pretahovana
