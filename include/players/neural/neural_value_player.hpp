#pragma once

#include <players/player.hpp>
#include <neural/inference/policy_value_predictor.hpp>

#include <bit>
#include <memory>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class NeuralValuePlayer final : public IPlayer<Geometry> {
public:
    explicit NeuralValuePlayer(std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor,
                               std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : predictor_(std::move(predictor)), node_limit_(node_limit) {
        if (!predictor_) throw std::invalid_argument("A neural value player needs a predictor");
    }

    // Score legal successor boards in hole order. Keep the best completed value, or the first legal move.
    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.reserve_return_time(start);
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        const auto expired = [&] { return Clock::now() >= limits.deadline; };
        Bitboard legal = board.legal_moves();
        if (!legal) return {.elapsed = Clock::now() - start};

        SearchResult result;
        result.move = Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
        std::vector<MctsPosition<Geometry>> children;
        for (auto holes = legal; holes && children.size() < limits.node_limit && !expired(); holes &= holes - 1) {
            auto child = board;
            const Move move{static_cast<std::uint8_t>(std::countr_zero(holes))};
            const Side next = child.play_unchecked(side, move);
            children.push_back({child, next});
        }
        const auto values = evaluate(children, expired);
        double best = -std::numeric_limits<double>::infinity();
        for (double opponent_value : values) {
            const double score = -opponent_value;
            if (score > best) {
                best = score;
                result.move = Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
            }
            legal &= legal - 1;
        }
        result.nodes_visited = values.size(); // Successfully scored successors.
        if (!legal) {
            result.completed_depth = 1;
            if (children.front().board.is_terminal()) result.exact_score = children.front().board.score(side);
        }
        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    // Preserve the deterministic fallback if the backend cannot supply usable scores.
    std::vector<double> evaluate(std::span<const MctsPosition<Geometry>> children,
                                 const typename PolicyValuePredictor<Geometry>::ShouldStop& expired) const {
        if (children.empty()) return {};
        try {
            auto values = predictor_->predict_values(children, expired);
            if (values.size() <= children.size() && std::ranges::all_of(values, is_valid_mcts_reward)) return values;
        } catch (const std::exception&) {
            // A runtime error invalidates this batch.
        }
        return {};
    }

    std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
