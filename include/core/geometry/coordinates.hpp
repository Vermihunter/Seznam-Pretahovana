#pragma once

#include <core/types.hpp>

namespace pretahovana {

constexpr std::optional<Axial> to_axial(int hole) {
    return CompetitionGeometry::to_axial(hole);
}

constexpr std::optional<int> to_hole(Axial cell) {
    return CompetitionGeometry::to_hole(cell);
}

} // namespace pretahovana
