#pragma once

#include <cli/common/number_option.hpp>
#include <search/alphabeta/alpha_beta_options.hpp>

#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::cli {

// Shared by tournament, train and compete so search settings have the same meaning.
inline bool parse_alpha_beta_option(std::string_view key, std::string_view value,
                                    AlphaBetaOptions& options) {
    if (key != "--max-depth" && key != "--node-limit" && key != "--endgame-empties") {
        return false;
    }

    const auto number = option_number<std::uint64_t>(key, value);
    if (key == "--max-depth") {
        if (number == 0 || number > std::numeric_limits<int>::max()) {
            throw std::invalid_argument("Invalid search depth");
        }
        options.max_depth = static_cast<int>(number);
    } else if (key == "--endgame-empties") {
        if (number > std::numeric_limits<int>::max()) {
            throw std::invalid_argument("Invalid endgame threshold");
        }
        options.endgame_empties = static_cast<int>(number);
    } else {
        options.node_limit = number;
    }
    return true;
}

} // namespace pretahovana::cli
