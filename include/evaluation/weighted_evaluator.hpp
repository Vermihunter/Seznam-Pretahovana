#pragma once

#include <evaluation/evaluation_breakdown.hpp>
#include <evaluation/evaluation_weights.hpp>
#include <evaluation/evaluator.hpp>
#include <evaluation/features/capture_potential.hpp>
#include <evaluation/features/connectivity.hpp>
#include <evaluation/features/multi_capture_threats.hpp>
#include <evaluation/features/stability.hpp>
#include <evaluation/features/vulnerability.hpp>
#include <evaluation/score_perspective.hpp>

#include <algorithm>
#include <bit>

namespace pretahovana {

// Estimate a stone margin from the enabled strategic features.
template <class Geometry = CompetitionGeometry>
class WeightedEvaluator final : public IEvaluator<Geometry> {
public:
    // Use material alone with the default weights.
    WeightedEvaluator() = default;

    // Keep this set of feature weights for the evaluator's lifetime.
    explicit WeightedEvaluator(const EvaluationWeights& weights) : weights_(weights) {}

    // This synchronous evaluator supports periodic deadline polling during search.
    bool supports_periodic_deadline_checks() const override {
        return true;
    }

    // Report the same terms used by search. On a full board only the actual margin counts.
    EvaluationBreakdown breakdown(const Board<Geometry>& board, Side side) const {
        if (board.is_terminal()) {
            return {.material = board.score(side)};
        }

        return contributions(board, side);
    }

private:
    // Widen before multiplying so large configured weights cannot overflow a feature.
    static constexpr std::int64_t weighted(std::int32_t weight, int advantage) {
        return static_cast<std::int64_t>(weight) * advantage;
    }

    // A distinct capture target is a vulnerable enemy stone, even if several moves can flip it.
    void add_capture_features(EvaluationBreakdown& result, const Board<Geometry>& board, Side side,
                              Side opponent) const {
        if (weights_.capture_opportunities) {
            const auto ours = capture_potential(board, side);
            const auto theirs = capture_potential(board, opponent);
            result.capture_opportunities =
                weighted(weights_.capture_opportunities,
                         ours.total_opportunities - theirs.total_opportunities);
            result.vulnerability =
                weighted(weights_.vulnerability, ours.distinct_stones - theirs.distinct_stones);
        } else if (weights_.vulnerability) {
            const int ours = std::popcount(vulnerable_stones(board, side));
            const int theirs = std::popcount(vulnerable_stones(board, opponent));
            result.vulnerability = weighted(weights_.vulnerability, theirs - ours);
        }
    }

    // Both threat features use the same per-move flip counts for each attacker.
    void add_multi_capture_features(EvaluationBreakdown& result, const Board<Geometry>& board,
                                    Side side, Side opponent) const {
        const auto ours = multi_capture_threats(board, side);
        const auto theirs = multi_capture_threats(board, opponent);
        result.largest_capture =
            weighted(weights_.largest_capture, ours.largest_capture - theirs.largest_capture);
        result.multi_capture_moves = weighted(
            weights_.multi_capture_moves, ours.multi_capture_moves - theirs.multi_capture_moves);
    }

    // Calculate enabled terms from the requested side's perspective before clamping their sum.
    EvaluationBreakdown contributions(const Board<Geometry>& board, Side side) const {
        const Side opponent = side == Side::first ? Side::second : Side::first;
        EvaluationBreakdown result;
        result.material = weighted(weights_.material, board.score(side));

        // Determine permanence for both colors in a single pass over empty holes.
        if (weights_.permanent) {
            const Bitboard permanent = permanent_stones_in(board, board.occupancy());
            const int first = std::popcount(permanent & board.first_stones());
            const int second = std::popcount(permanent & board.second_stones());
            result.permanent = weighted(weights_.permanent, score_for_side(first - second, side));
        }

        add_capture_features(result, board, side, opponent);
        if (weights_.connectivity) {
            result.connectivity =
                weighted(weights_.connectivity, connectivity_advantage(board, side));
        }
        if (weights_.position.corner || weights_.position.edge || weights_.position.interior) {
            result.position = positional_advantage(board, side, weights_.position);
        }

        if (weights_.largest_capture || weights_.multi_capture_moves) {
            add_multi_capture_features(result, board, side, opponent);
        }

        return result;
    }

    // Keep nonterminal search scores within the range of possible final margins.
    int estimate_for_first(const Board<Geometry>& board) const override {
        const auto total = contributions(board, Side::first).total();
        return static_cast<int>(
            std::clamp<std::int64_t>(total, -Geometry::board_size, Geometry::board_size));
    }

    EvaluationWeights weights_;
};

} // namespace pretahovana
