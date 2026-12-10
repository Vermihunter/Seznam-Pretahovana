#include "options.hpp"

#include <core/greedy_player.hpp>
#include <core/random_player.hpp>
#include <http/game_scheduler.hpp>

#include <algorithm>
#include <iostream>

namespace {
using namespace pretahovana;

nlohmann::json train_games(train::Options options) {
    options.client.concurrency = std::min(options.client.concurrency, options.games);
    auto make_player = [&]() -> std::unique_ptr<IPlayer<>> {
        if (options.player == "random") return std::make_unique<RandomPlayer<>>(std::random_device{}());
        return std::make_unique<GreedyPlayer<>>();
    };
    int remaining = options.games;
    auto next_game = [&](http::Client& client) -> http::GameRequest {
        if (!remaining) return std::nullopt;
        try {
            auto game = client.create_game(options.request);
            --remaining;
            return game;
        } catch (const http::HttpError& error) {
            if (error.status == 429 && error.details && error.details->error == "too_many_games") {
                return http::WaitForGameCompletion{};
            }
            throw;
        }
    };

    const auto games = http::run_remote_games(options.client, make_player, next_game);
    int won = 0, lost = 0, lost_on_time = 0;
    for (const auto& game : games) {
        switch (game.status) {
        case protocol::GameStatus::won: ++won; break;
        case protocol::GameStatus::lost: ++lost; break;
        case protocol::GameStatus::lost_on_time: ++lost_on_time; break;
        case protocol::GameStatus::playing: throw std::logic_error("Training game is still playing");
        }
    }
    return {{"games", games.size()}, {"won", won}, {"lost", lost}, {"lost_on_time", lost_on_time}};
}
} // namespace

int main(int argc, char** argv) {
    using namespace pretahovana;
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << train::usage << '\n';
        return 0;
    }
    try {
        std::cout << train_games(train::parse_options(argc, argv)).dump() << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
