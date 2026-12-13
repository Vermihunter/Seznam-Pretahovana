#pragma once

#include <search/mcts/mcts_options.hpp>
#include <training/self_play/temperature_schedule.hpp>

#include <limits>

namespace pretahovana::training {

// One fixed search configuration for both seats. Load search from the selected MCTS config.
struct MctsTeacherOptions {
    MctsOptions search;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    bool sample_visits =
        false; // Sample the played move; the target always keeps the full distribution.
    TemperatureSchedule temperature{}; // Applies when visit sampling is enabled.
};

} // namespace pretahovana::training
