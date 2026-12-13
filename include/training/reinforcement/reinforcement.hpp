#pragma once

#include <training/reinforcement/promotion.hpp>
#include <training/reinforcement/replay_buffer.hpp>
#include <training/self_play/parallel_generation.hpp>
#include <training/supervised/supervised_training.hpp>

namespace pretahovana::neural {

struct ReinforcementOptions {
    unsigned iterations = 1;
    unsigned games = 1; // Per iteration. Opening seeds advance by this many each time.
    unsigned workers = 1;
    std::uint32_t seed = 42;
    training::MctsTeacherOptions self_play{
        .sample_visits = true}; // Set the search budget, e.g. from load_mcts_options().
    DirichletRootNoise noise{.fraction = 0.25};

    training::ReplayOptions replay{.capacity = 100000};
    training::ReplayMix mix;
    unsigned training_steps = 1;
    unsigned batch_size = 64;
    double learning_rate = 0.001;
    double weight_decay = 0.01;
    c10::Device device = c10::kCPU;
    PromotionPolicy promotion;
    std::filesystem::path replay_directory; // Empty selects the run-local replay directory.

    void validate() const;
};

struct ReinforcementIteration {
    unsigned iteration;
    std::filesystem::path champion;
    std::filesystem::path candidate;
    std::size_t games;
    std::size_t generated_positions;
    std::size_t replay_positions;
    SplitMetrics training;
    std::optional<bool> promoted; // Empty until the evaluation decision has been recorded.
};

// Called only after candidate training has been published. Return the complete candidate tournament report, or nullopt to pause.
using CandidateEvaluation =
    std::function<std::optional<nlohmann::json>(const ReinforcementIteration&, std::stop_token)>;

// Run or resume offline iterations. Without an evaluator, return at the first candidate awaiting evaluation.
// Optional seed data is a preassigned teacher split. Its held-out openings remain excluded during self-play.
std::vector<ReinforcementIteration>
run_reinforcement(const std::filesystem::path& run, const std::filesystem::path& initial_champion,
                  const ReinforcementOptions& options, const CandidateEvaluation& evaluate = {},
                  std::stop_token stop = {}, const training::DatasetSplit<>* seed_data = nullptr);

} // namespace pretahovana::neural
