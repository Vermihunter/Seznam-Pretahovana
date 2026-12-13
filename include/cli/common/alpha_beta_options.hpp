#pragma once

#include <search/alphabeta/alpha_beta_options.hpp>
#include <charconv>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::cli {

// Shared by tournament, train and compete so search settings have the same meaning.
inline bool parse_alpha_beta_option(std::string_view key, std::string_view value, AlphaBetaOptions& options) {
    if (key != "--max-depth" && key != "--node-limit" && key != "--endgame-empties") return false;
    std::uint64_t number{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, number);
    if (error != std::errc{} || pos != end) throw std::invalid_argument("Invalid number for " + std::string(key));
    if (key == "--max-depth") {
        if (number == 0 || number > std::numeric_limits<int>::max()) throw std::invalid_argument("Invalid search depth");
        options.max_depth = static_cast<int>(number);
    } else if (key == "--endgame-empties") {
        if (number > std::numeric_limits<int>::max()) throw std::invalid_argument("Invalid endgame threshold");
        options.endgame_empties = static_cast<int>(number);
    } else {
        options.node_limit = number;
    }
    return true;
}

} // namespace pretahovana::cli
