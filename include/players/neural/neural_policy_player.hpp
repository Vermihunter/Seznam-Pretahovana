#pragma once

#include <players/player.hpp>
#include <neural/inference/policy_value_predictor.hpp>

#include <bit>
#include <memory>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class NeuralPolicyPlayer final : public IPlayer<Geometry> {
public:
    explicit NeuralPolicyPlayer(std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor,
                               std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : predictor_(std::move(predictor)), node_limit_(node_limit) {
        if (!predictor_) throw std::invalid_argument("A neural policy player needs a predictor");
    }

    // Evaluate the board once. Equal priors favor the lower hole index.
    // On an inference error or expired budget, return the first legal hole.
    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.reserve_return_time(start);
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        const auto expired = [&] { return Clock::now() >= limits.deadline; };
        const Bitboard legal = board.legal_moves();
        SearchResult result;
        if (legal) {
            result.move = Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
            if (limits.node_limit > 0 && !expired()) {
                result.nodes_visited = 1; // One root evaluation attempt.
                try {
                    const auto prediction = predictor_->predict({board, side}, expired);
                    if (prediction) result.move = highest_prior(legal, prediction->priors);
                } catch (const std::exception&) {
                    // Inference can fail at runtime. Keep the legal fallback already selected.
                }
            }
        }
        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    // Visit legal holes in increasing order and keep the first maximum.
    static Move highest_prior(Bitboard legal, const std::array<double, Geometry::board_size>& priors) {
        auto best = static_cast<std::uint8_t>(std::countr_zero(legal));
        for (legal &= legal - 1; legal; legal &= legal - 1) {
            const auto hole = static_cast<std::uint8_t>(std::countr_zero(legal));
            if (priors[hole] > priors[best]) best = hole;
        }
        return Move{best};
    }

    std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
