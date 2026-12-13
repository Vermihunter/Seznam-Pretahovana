#pragma once

#include <core/geometry/coordinates.hpp>

#include <array>

namespace pretahovana {

// Bit n of neighbour_masks[h] is set exactly when hole n touches hole h.
inline constexpr auto& neighbour_masks = CompetitionGeometry::neighbour_masks;

} // namespace pretahovana
