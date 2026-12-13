#pragma once

#include <core/move_probabilities.hpp>
#include <search/mcts/mcts_position.hpp>
#include <search/mcts/puct_score.hpp>
#include <search/mcts/rollout.hpp>
#include <search/mcts/uct_score.hpp>

#include <array>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <utility>

namespace pretahovana {

// Optional replacements for UCT selection, uniform priors and rollout evaluation.
template <class Geometry>
struct MctsPolicies {
    using Position = MctsPosition<Geometry>;
    using Priors = std::array<double, Geometry::board_size>;
    using ShouldStop = std::function<bool()>;

    // Higher scores are preferred. Equal scores keep child expansion order.
    std::function<double(std::uint64_t parent_visits, const MctsNode<Geometry>& child,
                         double exploration, double prior)>
        score_child;

    // Indexed by hole. Queried once per selected parent when the strategy uses priors.
    std::function<Priors(Position)> action_priors;

    // Nonterminal leaf value for its side to move in [-1, 1]. Return nullopt on cancellation.
    // Only the position can outlive the call. The stop callback belongs to the running search.
    std::function<std::optional<double>(Position, const ShouldStop&)> leaf_value;

    // Custom strategies reject malformed distributions by default. PUCT uses uniform legal priors.
    bool uniform_on_invalid_priors{};

    static MctsPolicies puct(std::function<Priors(Position)> priors = {}) {
        MctsPolicies policies;
        policies.score_child = puct_score<Geometry>;
        policies.action_priors = std::move(priors);
        policies.uniform_on_invalid_priors = true;
        return policies;
    }

    // UCT does not consume priors. Custom selection defaults to a uniform legal prior.
    std::optional<Priors> priors_for_selection(const MctsNode<Geometry>& parent) const {
        if (!score_child || !action_priors)
            return std::nullopt;
        auto priors = action_priors({parent.board, parent.to_move});
        try {
            validate_mcts_priors(parent.board, priors);
        } catch (const std::invalid_argument&) {
            if (uniform_on_invalid_priors)
                return std::nullopt;
            throw;
        }
        return priors;
    }

    double selection_score(const MctsNode<Geometry>& parent, const MctsNode<Geometry>& child,
                           Move move, double exploration,
                           const std::optional<Priors>& priors) const {
        if (!score_child)
            return uct_score(parent.visits, child, exploration);
        const double prior = priors ? (*priors)[move.hole] : parent.action_prior(move);
        return score_child(parent.visits, child, exploration, prior);
    }

    template <class MovePick, class Stop, class Reward>
    std::optional<double> evaluate_leaf(const MctsNode<Geometry>& leaf, MovePick& move_pick,
                                        Stop& should_stop, Reward& reward) const {
        if (leaf_value && !leaf.board.is_terminal()) {
            if (should_stop())
                return std::nullopt;
            return leaf_value({leaf.board, leaf.to_move}, std::ref(should_stop));
        }
        return rollout(leaf.board, leaf.to_move, move_pick, should_stop, reward);
    }
};

// A nonterminal position's legal holes share unit mass. Occupied holes have zero mass.
template <class Geometry>
void validate_mcts_priors(const Board<Geometry>& board,
                          const std::array<double, Geometry::board_size>& priors) {
    validate_move_probabilities(board, priors);
}

} // namespace pretahovana
