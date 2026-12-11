#pragma once

#include <core/mcts_options.hpp>
#include <filesystem>

namespace pretahovana {

// Load the project's config/mcts.json or a caller-supplied experiment file.
MctsOptions load_mcts_options();
MctsOptions load_mcts_options(const std::filesystem::path& config_file);

} // namespace pretahovana
