#pragma once

#include <llm/inference_budget.hpp>
#include <llm/move_decision.hpp>
#include <players/classical/greedy_player.hpp>

#include <bit>

namespace pretahovana::llm {

// Prepare a legal local move before building the prompt. Only a valid, on-time
// model reply for the same position can replace it.
template <class Geometry, class BuildRequest>
[[nodiscard]] MoveDecision
choose_move_with_fallback(const Board<Geometry>& board, Side side, SearchLimits limits,
                          std::chrono::steady_clock::duration inference_cap, Provider& provider,
                          BuildRequest build_request, std::stop_token stop = {}) {
    const InferenceBudget budget(limits, inference_cap);
    const auto legal = board.legal_moves();
    if (!legal)
        return {};
    if (limits.node_limit == 0) {
        return {Move{static_cast<std::uint8_t>(std::countr_zero(legal))},
                SearchLimitReason::node_limit};
    }

    GreedyPlayer<Geometry> greedy;
    const auto fallback = greedy.choose_move(board, side, limits).move;

    const MoveResponseValidator validator(board, side);
    const auto reply = budget.infer(provider, std::move(build_request), stop);
    std::optional<RequestMetrics> request;
    const auto* provider_error = std::get_if<ProviderError>(&reply.outcome);
    if (reply.request_latency) {
        request =
            RequestMetrics{*reply.request_latency, reply.usage.value_or(TokenUsage{}),
                           provider_error ? std::optional{provider_error->code} : std::nullopt,
                           reply.latency, reply.timings};
    }
    if (!validator.matches_position(board, side)) {
        // The prepared fallback may also be occupied on the new board.
        const auto current = greedy.choose_move(board, side, limits).move;
        if (!current)
            return {.request = request};
        return {current, MoveResponseError::stale_position, request};
    }
    if (provider_error)
        return {fallback, provider_error->code, request};

    const auto validated = validator.validate(std::get<std::string>(reply.outcome), board, side);
    if (auto error = budget.interruption(stop))
        return {fallback, error->code, request};
    if (const auto* error = std::get_if<MoveResponseError>(&validated))
        return {fallback, *error, request};
    return {.move = std::get<Move>(validated), .request = request};
}

} // namespace pretahovana::llm
