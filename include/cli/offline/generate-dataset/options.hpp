#pragma once

#include <training/self_play/parallel_generation.hpp>

namespace pretahovana::cli {

struct DatasetOptions {
    std::filesystem::path output;
    training::GenerationOptions generation;
};

struct SelfPlayArguments {
    std::filesystem::path model;
    std::string device = "auto";
    DirichletRootNoise noise{.fraction = 0.25};
};

// Resolve the selected teacher's configuration and command-line overrides before starting any games.
DatasetOptions parse_dataset_options(int argc, char* argv[], SelfPlayArguments* self_play = nullptr);

} // namespace pretahovana::cli
