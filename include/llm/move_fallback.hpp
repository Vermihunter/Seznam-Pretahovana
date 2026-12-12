#pragma once

#include <core/greedy_player.hpp>
#include <llm/inference_budget.hpp>
#include <llm/move_decision.hpp>

#include <bit>

namespace pretahovana::llm {

// Prepare a legal local move before building the prompt. Only a valid, on-time
// model reply for the same position can replace it.
template<class Geometry, class BuildRequest>
[[nodiscard]] MoveDecision choose_move_with_fallback(
    const Board<Geometry>& board, Side side, SearchLimits limits, std::chrono::steady_clock::duration inference_cap,
    Provider& provider, BuildRequest build_request, std::stop_token stop = {}) {
    const InferenceBudget budget(limits, inference_cap);
    const auto legal = board.legal_moves();
    if (!legal) return {};
    if (limits.node_limit == 0) {
        return {Move{static_cast<std::uint8_t>(std::countr_zero(legal))}, SearchLimitReason::node_limit};
    }

    GreedyPlayer<Geometry> greedy;
    const auto fallback = greedy.choose_move(board, side, limits).move;

    const MoveResponseValidator validator(board, side);
    const auto reply = budget.infer(provider, std::move(build_request), stop);
    if (!validator.matches_position(board, side)) {
        // The prepared fallback may also be occupied on the new board.
        const auto current = greedy.choose_move(board, side, limits).move;
        if (!current) return {};
        return {current, MoveResponseError::stale_position};
    }
    if (const auto* error = std::get_if<ProviderError>(&reply.outcome)) {
        return {fallback, error->code};
    }

    const auto validated = validator.validate(std::get<std::string>(reply.outcome), board, side);
    if (auto error = budget.interruption(stop)) return {fallback, error->code};
    if (const auto* error = std::get_if<MoveResponseError>(&validated)) return {fallback, *error};
    return {.move = std::get<Move>(validated)};
}

} // namespace pretahovana::llm
