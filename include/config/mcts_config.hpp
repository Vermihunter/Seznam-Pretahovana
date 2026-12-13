#pragma once

#include <search/mcts/mcts_options.hpp>

#include <filesystem>

namespace pretahovana {

// Location of config/mcts.json in the project used to build the executable.
std::filesystem::path default_mcts_config_path();

// Load the project's defaults or a caller-supplied experiment file.
MctsOptions load_mcts_options();
MctsOptions load_mcts_options(const std::filesystem::path& config_file);

} // namespace pretahovana
