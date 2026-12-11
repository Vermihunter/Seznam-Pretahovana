#pragma once

#include <core/mcts_position.hpp>
#include <core/rollout.hpp>
#include <core/uct_score.hpp>

#include <array>
#include <cmath>
#include <functional>
#include <stdexcept>

namespace pretahovana {

// Optional replacements for UCT selection, uniform priors and rollout evaluation.
template<class Geometry>
struct MctsPolicies {
    using Position = MctsPosition<Geometry>;
    using Priors = std::array<double, Geometry::board_size>;
    using ShouldStop = std::function<bool()>;

    // Higher scores are preferred. Equal scores keep child expansion order.
    std::function<double(std::uint64_t parent_visits, const MctsNode<Geometry>& child,
                         double exploration, double prior)> score_child;

    // Indexed by hole. Queried once per selected parent when the strategy uses priors.
    std::function<Priors(Position)> action_priors;

    // Nonterminal leaf value for its side to move in [-1, 1]. Return nullopt on cancellation.
    // Only the position can outlive the call. The stop callback belongs to the running search.
    std::function<std::optional<double>(Position, const ShouldStop&)> leaf_value;

    // UCT does not consume priors. Custom selection defaults to a uniform legal prior.
    std::optional<Priors> priors_for_selection(const MctsNode<Geometry>& parent) const {
        if (!score_child || !action_priors) return std::nullopt;
        auto priors = action_priors({parent.board, parent.to_move});
        validate_mcts_priors(parent.board, priors);
        return priors;
    }

    double selection_score(const MctsNode<Geometry>& parent, const MctsNode<Geometry>& child,
                           Move move, double exploration, const std::optional<Priors>& priors) const {
        if (!score_child) return uct_score(parent.visits, child, exploration);
        const double prior = priors ? (*priors)[move.hole] : parent.action_prior(move);
        return score_child(parent.visits, child, exploration, prior);
    }

    template<class MovePick, class Stop, class Reward>
    std::optional<double> evaluate_leaf(const MctsNode<Geometry>& leaf, MovePick& move_pick,
                                        Stop& should_stop, Reward& reward) const {
        if (leaf_value && !leaf.board.is_terminal()) {
            if (should_stop()) return std::nullopt;
            return leaf_value({leaf.board, leaf.to_move}, std::ref(should_stop));
        }
        return rollout(leaf.board, leaf.to_move, move_pick, should_stop, reward);
    }
};

// A nonterminal position's legal holes share unit mass. Occupied holes have zero mass.
template<class Geometry>
void validate_mcts_priors(const Board<Geometry>& board, const std::array<double, Geometry::board_size>& priors) {
    const auto legal = board.legal_moves();
    double total = 0;
    for (std::size_t hole = 0; hole < priors.size(); ++hole) {
        const double p = priors[hole];
        if (!std::isfinite(p) || p < 0 || p > 1 || (!(legal & (Bitboard{1} << hole)) && p != 0)) {
            throw std::invalid_argument("Invalid MCTS action prior");
        }
        total += p;
    }
    if (std::abs(total - (legal ? 1.0 : 0.0)) > 1e-6) {
        throw std::invalid_argument("MCTS action priors must sum to one on a nonterminal board");
    }
}

} // namespace pretahovana
