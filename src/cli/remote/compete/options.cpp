#include <cli/remote/compete/options.hpp>

#include <set>

namespace pretahovana::compete {

Options parse_options(int argc, char** argv) {
    if (argc < 2)
        throw std::invalid_argument("Choose start or resume");
    Options options{http::client_config()};
    const std::string_view command = argv[1];
    int i = 2;
    if (command == "resume") {
        if (i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Resume requires a match ID");
        }
        options.resume_id = argv[i++];
    } else if (command != "start") {
        throw std::invalid_argument("Choose start or resume");
    }

    std::set<std::string_view> seen;
    while (i < argc) {
        const std::string_view key = argv[i++];
        if (!seen.insert(key).second)
            throw std::invalid_argument("Duplicate competition option");
        if (key == "--confirm-start" && command == "start")
            continue;
        if (i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Missing competition option value");
        }
        const std::string_view value = argv[i++];
        if (cli::parse_remote_option(key, value, options.client, options.player))
            continue;
        if (key == "--checkpoint" && command == "start")
            options.checkpoint = value;
        else
            throw std::invalid_argument("Unknown option for " + std::string(command));
    }
    if (command == "start" && !seen.contains("--confirm-start")) {
        throw std::invalid_argument(
            "Starting consumes a match attempt. Pass --confirm-start to proceed.");
    }
    return options;
}

} // namespace pretahovana::compete
