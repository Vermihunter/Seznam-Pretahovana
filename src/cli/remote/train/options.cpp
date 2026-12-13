#include <cli/remote/train/options.hpp>

#include <limits>
#include <set>

namespace pretahovana::train {
namespace {

constexpr int training_levels = 13;

protocol::RequestedSide parse_side(std::string_view value) {
    if (value == "first")
        return protocol::RequestedSide::first;
    if (value == "second")
        return protocol::RequestedSide::second;
    if (value == "random")
        return protocol::RequestedSide::random;
    throw std::invalid_argument("Expected --side first, second or random");
}

} // namespace

protocol::CreateGameRequest Options::request_for_game(int issued) const {
    if (level)
        return {*level, side};
    // With 13 levels, alternating seats also swaps each level's seat on the next pass.
    const auto seat =
        issued % 2 == 0 ? protocol::RequestedSide::first : protocol::RequestedSide::second;
    return {1 + issued % training_levels, seat};
}

Options parse_options(int argc, char** argv) {
    Options options{http::client_config()};
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second)
            throw std::invalid_argument("Duplicate training option");
        if (++i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Missing training option value");
        }
        const std::string_view value = argv[i];
        if (cli::parse_remote_option(key, value, options.client, options.player))
            continue;
        if (key == "--level") {
            if (value == "all")
                options.level.reset();
            else
                options.level = cli::positive_integer(key, value, training_levels);
        } else if (key == "--side")
            options.side = parse_side(value);
        else if (key == "--games")
            options.games = cli::positive_integer(key, value, std::numeric_limits<int>::max());
        else {
            throw std::invalid_argument("Unknown training option");
        }
    }
    if (!options.level && seen.contains("--side"))
        throw std::invalid_argument("--level all assigns both sides; omit --side");
    return options;
}

} // namespace pretahovana::train
