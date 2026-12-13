#pragma once

#include <string_view>

namespace pretahovana::cli {

// These classical players can occupy either an offline or a remote seat.
inline bool is_classical_player(std::string_view name) {
    return name == "random" || name == "greedy" || name == "mcts" || name == "alpha-beta" ||
           name == "alpha-beta-vulnerability" || name == "alpha-beta-proof" ||
           name == "alpha-beta-score";
}

} // namespace pretahovana::cli
