#pragma once

#include <ATen/core/Tensor.h>

namespace pretahovana::neural {

// Map encoded boards [2H] or [B, 2H] to boolean masks with one entry per hole.
at::Tensor legal_move_mask(const at::Tensor& features);

// Normalize each row over legal holes. Full boards have zero probability everywhere.
at::Tensor masked_softmax(const at::Tensor& logits, const at::Tensor& legal);

// Return log probabilities directly, with negative infinity at every illegal hole.
at::Tensor masked_log_softmax(const at::Tensor& logits, const at::Tensor& legal);

} // namespace pretahovana::neural
