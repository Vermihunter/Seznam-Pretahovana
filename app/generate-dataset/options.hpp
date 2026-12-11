#pragma once

#include <training/parallel_generation.hpp>

namespace pretahovana::cli {

struct DatasetOptions {
    std::filesystem::path output;
    training::GenerationOptions generation;
};

// Resolve the selected teacher's configuration and command-line overrides before starting any games.
DatasetOptions parse_dataset_options(int argc, char* argv[]);

} // namespace pretahovana::cli
