#include <cli/common/command_output.hpp>
#include <cli/remote/compete/options.hpp>
#include <cli/runners.hpp>
#include <http/competition/match_checkpoint.hpp>

#include <iostream>

namespace {
using namespace pretahovana;

std::string start_match(const compete::Options& options) {
    http::Client client(options.client);
    const auto account = client.me();
    if (account.matches >= account.max_matches)
        throw std::runtime_error("Match allowance exhausted");
    const auto match = http::create_saved_match(client, options.checkpoint);
    std::cerr << "Started match " << match.id << ". Checkpoint saved to " << options.checkpoint
              << '\n';
    return match.id;
}
} // namespace

// Run the compete command and report its exit status.
int pretahovana::apps::run_compete(int argc, char** argv) {
    using namespace pretahovana;
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << compete::usage << cli::neural_help << '\n';
        return 0;
    }
    try {
        const auto options = compete::parse_options(argc, argv);
        const auto make_player = cli::player_factory(options.player);
        const auto id = options.resume_id ? *options.resume_id : start_match(options);
        const auto result = http::run_remote_match(options.client, id, make_player);
        const auto& match = result.match;
        const nlohmann::json score{{"match_id", match.id},   {"status", match.status},
                                   {"stones", match.stones}, {"games", match.games},
                                   {"first", match.first},   {"second", match.second}};
        std::cout << score.dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
