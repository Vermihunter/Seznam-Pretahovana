#pragma once

#include <neural/model/policy_value_options.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace pretahovana::cli {

// Settings saved with a supervised training checkpoint.
struct TrainConfig {
    int hidden_width = neural::PolicyValueOptions{}.hidden_width;
    int hidden_depth = neural::PolicyValueOptions{}.hidden_depth;
    std::uint32_t batch_size = 64;
    std::uint32_t seed = 42;
    double learning_rate = 0.001;
    double weight_decay = 0.01;
};

// Inputs, split and resume settings for a single training run.
struct TrainOptions {
    TrainConfig config;
    std::vector<std::filesystem::path> datasets;
    std::filesystem::path output;
    std::optional<std::filesystem::path> warm_start;
    std::optional<std::uint32_t> epochs;
    std::optional<std::string> device;
    unsigned validation_percent = 10;
    unsigned test_percent = 10;
    bool width_given = false;
    bool depth_given = false;
    bool resume = false;
};

// Read the training command line and check resume restrictions.
TrainOptions parse_train_options(int argc, char* argv[]);

} // namespace pretahovana::cli
