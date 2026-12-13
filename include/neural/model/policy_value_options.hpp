#pragma once

#include <core/geometry/geometry.hpp>

namespace pretahovana::neural {

// Each hole contributes two input features and one policy output.
struct PolicyValueOptions {
    int holes = CompetitionGeometry::board_size;
    int hidden_width = 128;
    int hidden_depth = 3;
};

} // namespace pretahovana::neural
