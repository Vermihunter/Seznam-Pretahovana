#pragma once

#include <search/alphabeta/alpha_beta_options.hpp>
#include <search/mcts/mcts_options.hpp>

#include <c10/core/Device.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <numbers>
#include <set>
#include <stop_token>

namespace pretahovana::neural {

struct CandidateTournamentOptions {
    unsigned opening_pairs = 20; // Per opponent, from the frozen v1 held-out fixture.
    MctsOptions mcts{.uct_exploration = std::numbers::sqrt2,
                     .simulation_limit = 10000,
                     .seed = 42,
                     .rollout = RolloutStrategy::capture_gain,
                     .endgame_empties = 6};
    AlphaBetaOptions alpha_beta{.node_limit = 10000}; // Its node cap applies to all four players.
    std::optional<std::chrono::milliseconds>
        move_time; // Unset for repeatable fixed-work evaluation.
    c10::Device device = c10::kCPU;
};

// Exclude training opening groups, including evicted replay experience. Each opponent faces
// the same boards, once per seat. Cancellation between games discards the partial report.
std::optional<nlohmann::json> evaluate_candidate(const std::filesystem::path& candidate,
                                                 const std::filesystem::path& champion,
                                                 const CandidateTournamentOptions& options,
                                                 const std::set<std::uint64_t>& training_openings,
                                                 std::stop_token stop = {});

} // namespace pretahovana::neural
