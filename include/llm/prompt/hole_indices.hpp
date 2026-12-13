#pragma once

#include <core/geometry/geometry.hpp>

#include <bit>
#include <vector>

namespace pretahovana::llm {

// List the set bits in engine hole order for prompts and response schemas.
inline std::vector<int> hole_indices(Bitboard mask) {
    std::vector<int> holes;
    while (mask != 0) {
        holes.push_back(std::countr_zero(mask));
        mask &= mask - 1;
    }
    return holes;
}

} // namespace pretahovana::llm
