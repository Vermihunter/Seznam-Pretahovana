#include <neural/inference/legal_move_mask.hpp>

#include <limits>

namespace pretahovana::neural {

at::Tensor legal_move_mask(const at::Tensor& features) {
    TORCH_CHECK(features.dim() == 1 || features.dim() == 2,
                "Expected one encoded board or a batch of boards");
    const auto width = features.size(-1);
    TORCH_CHECK(width > 0 && width % 2 == 0, "Expected two equal, nonempty stone planes");

    const auto holes = width / 2;
    const auto own = features.narrow(-1, 0, holes);
    const auto opponent = features.narrow(-1, holes, holes);
    return own.eq(0).logical_and(opponent.eq(0));
}

at::Tensor masked_log_softmax(const at::Tensor& logits, const at::Tensor& legal) {
    TORCH_CHECK(logits.dim() == 1 || logits.dim() == 2, "Expected one policy vector or a batch");
    TORCH_CHECK(logits.sizes() == legal.sizes(),
                "Each policy score needs a matching legal-mask entry");
    TORCH_CHECK(logits.is_floating_point() && legal.scalar_type() == at::kBool,
                "Expected floating-point policy scores and a boolean legal mask");

    constexpr auto negative_infinity = -std::numeric_limits<double>::infinity();
    const auto masked = logits.masked_fill(legal.logical_not(), negative_infinity);
    const auto terminal = legal.any(-1, /*keepdim=*/true).logical_not();
    // Give terminal rows finite inputs so log_softmax never normalizes an all-infinite row.
    const auto log_probabilities = masked.masked_fill(terminal, 0).log_softmax(-1);
    return log_probabilities.masked_fill(terminal, negative_infinity);
}

at::Tensor masked_softmax(const at::Tensor& logits, const at::Tensor& legal) {
    return masked_log_softmax(logits, legal).exp();
}

} // namespace pretahovana::neural
