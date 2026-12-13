#pragma once

#include <ATen/core/Tensor.h>

namespace pretahovana::neural {

// Batched predictions have shapes [boards, holes] and [boards, 1].
struct PolicyValueOutput {
    at::Tensor policy_logits;
    at::Tensor value; // Predicted normalized stone difference for the player to move.
};

} // namespace pretahovana::neural
