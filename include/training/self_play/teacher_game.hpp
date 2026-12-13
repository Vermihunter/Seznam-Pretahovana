#pragma once

#include <core/game/opening.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/mcts_player.hpp>
#include <training/dataset/dataset.hpp>
#include <training/self_play/mcts_teacher_options.hpp>
#include <training/self_play/sample_visit_move.hpp>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace pretahovana::training {
namespace detail {

template <class Geometry>
struct TeacherDecision {
    Move move;
    typename TrainingSample<Geometry>::Policy policy{};
    std::optional<std::uint64_t> policy_simulations{};
};

// Keep configuration details alongside the budget so a game can be reproduced.
inline std::string teacher_name(const MctsTeacherOptions& options, bool neural = false) {
    const auto& search = options.search;
    std::ostringstream name;
    name.imbue(std::locale::classic());
    name << (neural ? "neural-mcts puct=" : "mcts uct=")
         << std::setprecision(std::numeric_limits<double>::max_digits10) << search.uct_exploration
         << " seed=" << search.seed;
    if (!neural)
        name << " rollout="
             << (search.rollout == RolloutStrategy::capture_gain ? "capture_gain"
                                                                 : "uniform_random");
    name << " move=" << (options.sample_visits ? "sample_visits" : "most_visited");
    if (options.sample_visits && options.temperature.initial != 1.0)
        name << " temperature=" << options.temperature.initial;
    if (options.sample_visits && options.temperature.greedy_from_ply)
        name << " greedy_from_ply=" << *options.temperature.greedy_from_ply;
    return name.str();
}

inline void record_node_limit(SearchBudget& budget, std::uint64_t limit) {
    if (limit != std::numeric_limits<std::uint64_t>::max())
        budget.nodes = limit;
}

using MoveTime = std::optional<std::chrono::milliseconds>;

inline void record_move_time(SearchBudget& budget, MoveTime duration) {
    if (!duration)
        return;
    if (duration->count() <= 0)
        throw std::invalid_argument("Move time must be positive");
    budget.move_time_ms = duration->count();
}

inline SearchLimits limits_for_move(MoveTime duration) {
    SearchLimits limits;
    if (duration) {
        using Clock = std::chrono::steady_clock;
        const auto now = Clock::now();
        if (*duration <
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::time_point::max() - now)) {
            limits.deadline = now + *duration;
        }
    }
    return limits;
}

template <class Geometry>
GameMetadata<Geometry> teacher_metadata(std::uint64_t game_id, const MctsTeacherOptions& options,
                                        MoveTime move_time, bool neural = false) {
    options.search.validate();
    validate_temperature(options.temperature.initial);
    if (options.search.endgame_empties != 0) {
        throw std::invalid_argument(
            "MCTS teacher requires endgame_empties=0 to provide root visits at every ply");
    }
    GameMetadata<Geometry> metadata{.game_id = game_id, .teacher = teacher_name(options, neural)};
    metadata.budget.simulations = options.search.simulation_limit;
    record_node_limit(metadata.budget, options.node_limit);
    record_move_time(metadata.budget, move_time);
    return metadata;
}

template <class Geometry>
GameMetadata<Geometry> teacher_metadata(std::uint64_t game_id, const AlphaBetaOptions& options,
                                        MoveTime move_time) {
    options.validate();
    GameMetadata<Geometry> metadata{.game_id = game_id};
    metadata.teacher = "alpha-beta material table_bytes=" + std::to_string(options.table_bytes) +
                       " endgame_empties=" + std::to_string(options.endgame_empties);
    metadata.budget.depth = options.max_depth;
    record_node_limit(metadata.budget, options.node_limit);
    record_move_time(metadata.budget, move_time);
    return metadata;
}

template <class Geometry, class Decide>
std::optional<TrainingGame<Geometry>> play_teacher_game(GameMetadata<Geometry> metadata,
                                                        std::uint32_t opening_seed, Decide decide,
                                                        const std::function<bool()>& should_stop) {
    auto board = generate_opening<Geometry>(opening_seed).board;
    Side side = Side::first;
    metadata.seed = opening_seed;
    metadata.opening_group = PositionKey::from(board, side).hash();
    TrainingGame<Geometry> game{std::move(metadata), {}};

    while (!board.is_terminal()) {
        if (should_stop && should_stop())
            return std::nullopt;
        const auto decision = decide(board, side);
        if (!decision)
            return std::nullopt;
        game.samples.push_back(TrainingSample<Geometry>::pending(
            game.metadata, board, side, decision->policy, decision->policy_simulations));
        const auto next = board.play(side, decision->move);
        if (!next)
            throw std::logic_error("Teacher selected an illegal move");
        side = *next;
    }
    if (should_stop && should_stop())
        return std::nullopt;
    for (auto& sample : game.samples)
        sample.finalize(board);
    return game;
}

template <class Geometry>
std::optional<TrainingGame<Geometry>>
play_mcts_game(GameMetadata<Geometry> metadata, std::uint32_t opening_seed,
               const MctsTeacherOptions& options, MctsPlayerBase<Geometry>& player,
               const std::function<bool()>& should_stop, MoveTime move_time) {
    std::mt19937 rng(opening_seed);
    using Decision = detail::TeacherDecision<Geometry>;
    const auto decide = [&](const Board<Geometry>& board, Side side) -> std::optional<Decision> {
        const auto result = player.choose_move(board, side, detail::limits_for_move(move_time));
        const auto target = player.root_policy_target();
        if (!result.move || !target)
            return std::nullopt;
        auto move = result.move;
        if (options.sample_visits) {
            const double temperature = options.temperature.at(std::popcount(board.occupancy()));
            move = sample_visit_move(board, *target, temperature, rng);
            if (!move)
                return std::nullopt;
        }
        Decision decision{*move};
        const auto& policy = target->probabilities;
        std::copy(policy.begin(), policy.end(), decision.policy.begin());
        decision.policy_simulations = target->simulations;
        return decision;
    };
    return detail::play_teacher_game(std::move(metadata), opening_seed, decide, should_stop);
}

} // namespace detail

/**
 * Play a complete MCTS teacher game after four seeded random placements.
 * Targets include all root visits, including retained visits. The game seed also
 * drives optional move sampling. The MCTS search uses its own configured seed.
 * Cancellation is checked between searches and before returning the completed game.
 * Return nullopt on cancellation or when a position has no completed child visits.
 */
template <class Geometry = CompetitionGeometry>
std::optional<TrainingGame<Geometry>>
collect_teacher_game(std::uint64_t game_id, std::uint32_t opening_seed,
                     const MctsTeacherOptions& options,
                     const std::function<bool()>& should_stop = {},
                     std::optional<std::chrono::milliseconds> move_time = std::nullopt) {
    MctsPlayer<Geometry> player(options.search, options.node_limit);
    auto metadata = detail::teacher_metadata<Geometry>(game_id, options, move_time);
    return detail::play_mcts_game(std::move(metadata), opening_seed, options, player, should_stop,
                                  move_time);
}

// Alpha-beta uses material evaluation and one-hot targets. A fallback without a completed depth discards the game.
template <class Geometry = CompetitionGeometry>
std::optional<TrainingGame<Geometry>>
collect_teacher_game(std::uint64_t game_id, std::uint32_t opening_seed,
                     const AlphaBetaOptions& options, const std::function<bool()>& should_stop = {},
                     std::optional<std::chrono::milliseconds> move_time = std::nullopt) {
    AlphaBetaPlayer<Geometry> player(options);
    auto metadata = detail::teacher_metadata<Geometry>(game_id, options, move_time);

    using Decision = detail::TeacherDecision<Geometry>;
    const auto decide = [&](const Board<Geometry>& board, Side side) -> std::optional<Decision> {
        const auto result = player.choose_move(board, side, detail::limits_for_move(move_time));
        if (!result.move || result.completed_depth == 0)
            return std::nullopt;
        Decision decision{*result.move};
        decision.policy.at(result.move->hole) = 1;
        return decision;
    };
    return detail::play_teacher_game(std::move(metadata), opening_seed, decide, should_stop);
}

} // namespace pretahovana::training
