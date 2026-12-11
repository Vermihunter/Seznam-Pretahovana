#pragma once

#include <core/mcts_search_statistics.hpp>
#include <nlohmann/json.hpp>
#include <utility>

namespace pretahovana {

// Shared by tournament reports and remote game logs.
inline void to_json(nlohmann::json& out, const MctsSearchStatistics& stats) {
    auto visits = nlohmann::json::array();
    for (const auto& count : stats.root_visits) {
        visits.push_back(count ? nlohmann::json(*count) : nlohmann::json(nullptr));
    }
    out = {{"completed_simulations", stats.completed_simulations}, {"tree_nodes", stats.tree_nodes},
           {"max_depth", stats.max_depth}, {"root_visits", std::move(visits)}, {"reused_nodes", stats.reused_nodes}};
}

} // namespace pretahovana
