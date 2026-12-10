#pragma once

#include <cstdint>
#include <limits>

namespace pretahovana {

struct AlphaBetaOptions {
    int max_depth = 4;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
};

} // namespace pretahovana
