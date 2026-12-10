#include "options.hpp"

#include <charconv>
#include <limits>
#include <set>

namespace pretahovana::train {
namespace {

int positive_integer(std::string_view option, std::string_view text, int max) {
    int value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end || value < 1 || value > max) {
        throw std::invalid_argument("Invalid value for " + std::string(option));
    }
    return value;
}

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
        if (key == "--url") options.client.base_url = value;
        else if (key == "--level") options.request.level = positive_integer(key, value, 13);
        else if (key == "--side") options.request.side = parse_side(value);
        else if (key == "--games") options.games = positive_integer(key, value, std::numeric_limits<int>::max());
        else if (key == "--concurrency") options.client.concurrency = positive_integer(key, value, 20);
        else if (key == "--player") {
            if (value != "greedy" && value != "random") throw std::invalid_argument("Expected --player greedy or random");
            options.player = value;
        } else {
            throw std::invalid_argument("Unknown training option");
        }
    }
    return options;
}

} // namespace pretahovana::train
