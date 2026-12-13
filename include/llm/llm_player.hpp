#pragma once

#include <llm/move_fallback.hpp>
#include <llm/prompt/board_state_prompt.hpp>
#include <llm/prompt/move_response_schema.hpp>
#include <llm/prompt/rules_prompt.hpp>

#include <memory>
#include <stdexcept>
#include <utility>

namespace pretahovana::llm {

// Each player owns its provider. Each turn starts a fresh request with the rules and current position.
template <class Geometry = CompetitionGeometry>
class LLMPlayer final : public IPlayer<Geometry> {
    using Clock = std::chrono::steady_clock;

public:
    LLMPlayer(std::unique_ptr<Provider> provider, ModelConfig model, Clock::duration inference_cap,
              std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : provider_(std::move(provider)), model_(std::move(model)), inference_cap_(inference_cap),
          node_limit_(node_limit) {
        if (!provider_)
            throw std::invalid_argument("An LLM player requires a provider");
    }

    // One visited node means the player started preparing a model evaluation for this position.
    SearchResult choose_move(const Board<Geometry>& board, Side side,
                             SearchLimits limits) override {
        const auto start = Clock::now();
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        SearchResult result;
        auto build_request = [&] {
            result.nodes_visited = 1;
            return InferenceRequest{
                .messages = {rules_, board_state_prompt(board, side)},
                .response_schema = move_response_schema(board).value(),
                .model = model_,
            };
        };
        last_decision_ = choose_move_with_fallback(board, side, limits, inference_cap_, *provider_,
                                                   build_request);
        result.move = last_decision_->move;
        result.llm = std::make_shared<const MoveDecision>(*last_decision_);
        result.elapsed = Clock::now() - start;
        return result;
    }

    // Inspect the most recent choice and its fallback reason, if any.
    [[nodiscard]] const std::optional<MoveDecision>& last_decision() const {
        return last_decision_;
    }

    void reset() override {
        last_decision_.reset();
    }

private:
    std::unique_ptr<Provider> provider_;
    ModelConfig model_;
    Clock::duration inference_cap_;
    std::uint64_t node_limit_;
    PromptMessage rules_ = rules_prompt<Geometry>();
    std::optional<MoveDecision> last_decision_;
};

} // namespace pretahovana::llm
