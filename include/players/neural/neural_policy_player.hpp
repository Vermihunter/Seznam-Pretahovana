#pragma once

#include <neural/inference/policy_value_predictor.hpp>
#include <players/legal_fallback.hpp>
#include <players/player.hpp>

#include <bit>
#include <memory>

namespace pretahovana {

// Choose a move using the predicted priors at the current position.
template <class Geometry = CompetitionGeometry>
class NeuralPolicyPlayer final : public IPlayer<Geometry> {
public:
    // Bind this player to one predictor and its per-move node cap.
    explicit NeuralPolicyPlayer(
        std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor,
        std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : predictor_(std::move(predictor)), node_limit_(node_limit) {
        if (!predictor_) {
            throw std::invalid_argument("A neural policy player needs a predictor");
        }
    }

    // Evaluate the board once. Equal priors favor the lower hole index.
    // On an inference error or expired budget, return the first legal hole.
    SearchResult choose_move(const Board<Geometry>& board, Side side,
                             SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.reserve_return_time(start);
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        const Bitboard legal = board.legal_moves();
        SearchResult result;
        result.move = lowest_legal_move(legal);

        // A terminal board or exhausted budget needs no inference.
        if (result.move && limits.node_limit > 0 && Clock::now() < limits.deadline) {
            result.nodes_visited = 1;
            if (auto move = predict_move(board, side, legal, limits.deadline)) {
                result.move = move;
            }
        }

        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    // Return a model-selected move only when prediction succeeds within the budget.
    std::optional<Move> predict_move(const Board<Geometry>& board, Side side, Bitboard legal,
                                     std::chrono::steady_clock::time_point deadline) const {
        // Check the deadline before and after the provider runs.
        const auto expired = [deadline] { return std::chrono::steady_clock::now() >= deadline; };
        try {
            if (const auto prediction = predictor_->predict({board, side}, expired)) {
                return highest_prior(legal, prediction->priors);
            }
        } catch (const std::exception&) {
            // The caller already has a legal move if inference fails.
        }

        return std::nullopt;
    }

    // Visit legal holes in increasing order and keep the first maximum.
    static Move highest_prior(Bitboard legal,
                              const std::array<double, Geometry::board_size>& priors) {
        auto best = static_cast<std::uint8_t>(std::countr_zero(legal));
        for (legal &= legal - 1; legal; legal &= legal - 1) {
            const auto hole = static_cast<std::uint8_t>(std::countr_zero(legal));
            if (priors[hole] > priors[best]) {
                best = hole;
            }
        }
        return Move{best};
    }

    std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
