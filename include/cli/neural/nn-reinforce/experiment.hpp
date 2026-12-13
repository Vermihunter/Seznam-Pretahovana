#pragma once

#include <nlohmann/json_fwd.hpp>

#include <filesystem>
#include <optional>
#include <vector>

namespace pretahovana::cli {

struct ExperimentArguments {
    std::filesystem::path output, config, initial, replay;
    std::vector<std::filesystem::path> datasets, exclude_datasets;
    std::optional<unsigned> iterations;
    bool random = false;
    bool resume = false;
};

nlohmann::json run_experiment(const ExperimentArguments& args);

} // namespace pretahovana::cli
