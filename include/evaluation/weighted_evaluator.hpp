#pragma once

#include <evaluation/features/vulnerability.hpp>
#include <evaluation/features/stability.hpp>
#include <evaluation/features/capture_potential.hpp>
#include <evaluation/features/connectivity.hpp>
#include <evaluation/evaluation_breakdown.hpp>
#include <evaluation/evaluation_weights.hpp>
#include <evaluation/evaluator.hpp>
#include <evaluation/features/multi_capture_threats.hpp>

#include <algorithm>
#include <bit>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class WeightedEvaluator final : public IEvaluator<Geometry> {
public:
    WeightedEvaluator() = default;
    explicit WeightedEvaluator(EvaluationWeights weights) : weights_(weights) {}

    bool supports_periodic_deadline_checks() const override { return true; }

    // Report the same terms used by search. On a full board only the actual margin counts.
    EvaluationBreakdown breakdown(const Board<Geometry>& board, Side side) const {
        if (board.is_terminal()) return {.material = board.score(side)};
        return contributions(board, side);
    }

private:
    // Widen before multiplying so large configured weights cannot overflow a feature.
    static constexpr std::int64_t weighted(std::int32_t weight, int advantage) {
        return static_cast<std::int64_t>(weight) * advantage;
    }

    EvaluationBreakdown contributions(const Board<Geometry>& board, Side side) const {
        const Side opponent = side == Side::first ? Side::second : Side::first;
        EvaluationBreakdown result;
        result.material = weighted(weights_.material, board.score(side));

        if (weights_.permanent) {
            const int ours = std::popcount(permanent_stones(board, side));
            const int theirs = std::popcount(permanent_stones(board, opponent));
            result.permanent = weighted(weights_.permanent, ours - theirs);
        }
        if (weights_.capture_opportunities) {
            const auto ours = capture_potential(board, side);
            const auto theirs = capture_potential(board, opponent);
            result.capture_opportunities = weighted(weights_.capture_opportunities,
                                                    ours.total_opportunities - theirs.total_opportunities);
            // Each distinct capture target is a vulnerable stone for the other side.
            result.vulnerability = weighted(weights_.vulnerability, ours.distinct_stones - theirs.distinct_stones);
        } else if (weights_.vulnerability) {
            const int ours = std::popcount(vulnerable_stones(board, side));
            const int theirs = std::popcount(vulnerable_stones(board, opponent));
            result.vulnerability = weighted(weights_.vulnerability, theirs - ours);
        }
        if (weights_.connectivity) {
            result.connectivity = weighted(weights_.connectivity, connectivity_advantage(board, side));
        }
        if (weights_.position.corner || weights_.position.edge || weights_.position.interior) {
            result.position = positional_advantage(board, side, weights_.position);
        }
        if (weights_.largest_capture || weights_.multi_capture_moves) {
            const auto ours = multi_capture_threats(board, side);
            const auto theirs = multi_capture_threats(board, opponent);
            result.largest_capture = weighted(weights_.largest_capture, ours.largest_capture - theirs.largest_capture);
            result.multi_capture_moves = weighted(weights_.multi_capture_moves, ours.multi_capture_moves - theirs.multi_capture_moves);
        }
        return result;
    }

    int estimate_for_first(const Board<Geometry>& board) const override {
        const auto total = contributions(board, Side::first).total();
        return static_cast<int>(std::clamp<std::int64_t>(total, -Geometry::board_size, Geometry::board_size));
    }

    EvaluationWeights weights_;
};

} // namespace pretahovana
