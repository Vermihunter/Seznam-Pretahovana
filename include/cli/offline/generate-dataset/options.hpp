#pragma once

#include <training/self_play/parallel_generation.hpp>

namespace pretahovana::cli {

// Offline generation starts with one game at a reproducible opening seed.
struct DatasetOptions {
    std::filesystem::path output;
    training::GenerationOptions generation{.games = 1, .seed = 42};
};

// Additional arguments accepted when a neural model supplies the teacher.
struct SelfPlayArguments {
    std::filesystem::path model;
    std::string device = "auto";
    DirichletRootNoise noise{.fraction = 0.25};
};

// Resolve the selected teacher's configuration and command-line overrides before starting any games.
DatasetOptions parse_dataset_options(int argc, char* argv[],
                                     SelfPlayArguments* self_play = nullptr);

} // namespace pretahovana::cli
