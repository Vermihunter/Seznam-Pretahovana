#pragma once

#include <neural/inference/policy_value_predictor.hpp>
#include <search/mcts/dirichlet_root_noise.hpp>
#include <training/self_play/mcts_teacher_options.hpp>

#include <memory>

namespace pretahovana::training {

// All workers share the frozen predictor. Each game creates its own search tree and random generators.
template <class Geometry = CompetitionGeometry>
struct SelfPlayOptions {
    MctsTeacherOptions mcts;
    DirichletRootNoise noise;
    std::shared_ptr<const PolicyValuePredictor<Geometry>> model;
    std::optional<std::uint32_t>
        checkpoint_crc32; // Distinguishes files with the same embedded model ID.
};

} // namespace pretahovana::training
