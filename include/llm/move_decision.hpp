#pragma once

#include <llm/inference_result.hpp>
#include <llm/move_response_validator.hpp>

namespace pretahovana::llm {

enum class MoveSource { terminal, model, fallback };
using FallbackReason = std::variant<ProviderErrorCode, MoveResponseError>;

// Describes the selected hole and why a local move was needed, if applicable.
struct MoveDecision {
    std::optional<Move> move;
    std::optional<FallbackReason> fallback_reason;

    [[nodiscard]] MoveSource source() const {
        if (!move) return MoveSource::terminal;
        return fallback_reason ? MoveSource::fallback : MoveSource::model;
    }
};

} // namespace pretahovana::llm
