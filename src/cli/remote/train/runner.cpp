#include <cli/runners.hpp>
#include <cli/remote/train/options.hpp>
#include <cli/remote/train/official_training.hpp>
#include <cli/remote/train/report.hpp>

#include <http/competition/game_scheduler.hpp>

#include <algorithm>
#include <iostream>

namespace {
using namespace pretahovana;

void check_training_quota(const http::ClientConfig& config, int requested) {
    const auto account = http::Client(config).me();
    const int available = std::max(0, account.max_games - account.games);
    if (requested > available) {
        throw std::runtime_error("Insufficient training quota: requested " + std::to_string(requested)
                                 + ", available " + std::to_string(available));
    }
}

nlohmann::json train_games(train::Options options) {
    const auto make_player = cli::player_factory(options.player);
    train::prepare_official_training(options.client);
    options.client.log_player = options.player.name;
    check_training_quota(options.client, options.games);
    options.client.concurrency = std::min(options.client.concurrency, options.games);
    int issued = 0;
    auto next_game = [&](http::Client& client) -> http::GameRequest {
        if (issued == options.games) return std::nullopt;
        try {
            auto game = client.create_game(options.request_for_game(issued));
            ++issued;
            return game;
        } catch (const http::HttpError& error) {
            if (error.status == 429 && error.details && error.details->error == "too_many_games") {
                return http::WaitForGameCompletion{};
            }
            throw;
        }
    };

    train::Report report;
    auto on_finished = [&](const protocol::Game& game, const http::SubmissionTiming& timing) {
        report.record(game, timing);
    };
    http::run_remote_games(options.client, make_player, next_game, {}, on_finished);
    return report.json();
}
} // namespace

int pretahovana::apps::run_train(int argc, char** argv) {
    using namespace pretahovana;
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << train::usage << cli::neural_help << '\n';
        return 0;
    }
    try {
        std::cout << train_games(train::parse_options(argc, argv)).dump() << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
