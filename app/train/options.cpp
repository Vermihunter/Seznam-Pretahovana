#include "options.hpp"

#include "../remote_player_options.hpp"
#include <limits>
#include <set>

namespace pretahovana::train {
namespace {

protocol::RequestedSide parse_side(std::string_view value) {
    if (value == "first") return protocol::RequestedSide::first;
    if (value == "second") return protocol::RequestedSide::second;
    if (value == "random") return protocol::RequestedSide::random;
    throw std::invalid_argument("Expected --side first, second or random");
}

} // namespace

Options parse_options(int argc, char** argv) {
    Options options{http::client_config()};
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second) throw std::invalid_argument("Duplicate training option");
        if (++i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Missing training option value");
        }
        const std::string_view value = argv[i];
        if (cli::parse_remote_option(key, value, options.client, options.player, options.search)) continue;
        if (key == "--level") options.request.level = cli::positive_integer(key, value, 13);
        else if (key == "--side") options.request.side = parse_side(value);
        else if (key == "--games") options.games = cli::positive_integer(key, value, std::numeric_limits<int>::max());
        else {
            throw std::invalid_argument("Unknown training option");
        }
    }
    return options;
}

} // namespace pretahovana::train
