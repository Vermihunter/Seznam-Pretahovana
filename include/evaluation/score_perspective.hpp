#pragma once

#include <core/types.hpp>

#include <concepts>

namespace pretahovana {

// Express a first-player margin in the requested player's score units.
template <std::signed_integral Score>
constexpr Score score_for_side(Score first_player_margin, Side side) {
    return side == Side::first ? first_player_margin : -first_player_margin;
}

} // namespace pretahovana
