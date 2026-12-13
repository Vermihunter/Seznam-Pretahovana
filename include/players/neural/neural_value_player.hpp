#pragma once

#include <neural/inference/policy_value_predictor.hpp>
#include <players/legal_fallback.hpp>
#include <players/player.hpp>

#include <bit>
#include <memory>

namespace pretahovana {

// Choose a move using the predicted opponent values of legal successors.
template <class Geometry = CompetitionGeometry>
class NeuralValuePlayer final : public IPlayer<Geometry> {
public:
    // Bind this player to one predictor and its per-move node cap.
    explicit NeuralValuePlayer(std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor,
                               std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : predictor_(std::move(predictor)), node_limit_(node_limit) {
        if (!predictor_) {
            throw std::invalid_argument("A neural value player needs a predictor");
        }
    }

    // Score legal successor boards in hole order. Keep the best completed value, or the first legal move.
    SearchResult choose_move(const Board<Geometry>& board, Side side,
                             SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.reserve_return_time(start);
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        const Bitboard legal = board.legal_moves();
        SearchResult result;
        result.move = lowest_legal_move(legal);

        // Only nonterminal positions have successors to score.
        if (result.move) {
            const auto children = legal_successors(board, side, legal, limits);
            // The provider may return a completed prefix when time runs out.
            const auto expired = [&] { return Clock::now() >= limits.deadline; };
            const auto values = evaluate(children, expired);
            select_completed_move(result, legal, values);

            // With a single vacancy, the evaluated child gives an exact final margin.
            if (result.completed_depth && children.front().board.is_terminal()) {
                result.exact_score = children.front().board.score(side);
            }
        }

        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    // Generate successors in hole order so each prediction maps back to its legal move.
    static std::vector<MctsPosition<Geometry>>
    legal_successors(const Board<Geometry>& board, Side side, Bitboard legal, SearchLimits limits) {
        std::vector<MctsPosition<Geometry>> children;
        while (legal && children.size() < limits.node_limit &&
               std::chrono::steady_clock::now() < limits.deadline) {
            const Move move{static_cast<std::uint8_t>(detail::pop_lowest_hole(legal))};
            auto child = board;
            const Side next = child.play_unchecked(side, move);
            children.push_back({child, next});
        }

        return children;
    }

    // Minimize the opponent's value, keeping the lowest hole on a tie.
    static void select_completed_move(SearchResult& result, Bitboard legal,
                                      std::span<const double> values) {
        double lowest = std::numeric_limits<double>::infinity();
        for (double value : values) {
            const Move move{static_cast<std::uint8_t>(detail::pop_lowest_hole(legal))};
            if (value < lowest) {
                lowest = value;
                result.move = move;
            }
        }

        // A partial batch selects a move but cannot claim a complete one-ply search.
        result.nodes_visited = values.size();
        if (!legal) {
            result.completed_depth = 1;
        }
    }

    // Preserve the deterministic fallback if the backend cannot supply usable scores.
    std::vector<double>
    evaluate(std::span<const MctsPosition<Geometry>> children,
             const typename PolicyValuePredictor<Geometry>::ShouldStop& expired) const {
        if (children.empty()) {
            return {};
        }

        try {
            auto values = predictor_->predict_values(children, expired);
            if (values.size() <= children.size() &&
                std::ranges::all_of(values, is_valid_mcts_reward)) {
                return values;
            }
        } catch (const std::exception&) {
            // A runtime error invalidates this batch.
        }
        return {};
    }

    std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
