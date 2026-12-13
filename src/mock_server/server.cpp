#include <mock_server/server.hpp>

#include <drogon/HttpAppFramework.h>
#include <mock_server/middleware/bearer_auth.hpp>
#include <mock_server/controllers/responses.hpp>
#include <mock_server/controllers/games_controller.hpp>
#include <mock_server/controllers/matches_controller.hpp>
#include <mock_server/controllers/rules_controller.hpp>

#include <iostream>

namespace pretahovana::mock_server {

void configure_server(drogon::HttpAppFramework& server, const Options& options) {
    server.addListener(options.address, options.port).setFileTypes({});
    server.registerMiddleware(std::make_shared<NetworkDelayMiddleware>(options.network_delay));
    server.registerMiddleware(std::make_shared<MoveFaultMiddleware>(options.move_faults));
    install_bearer_auth(server, options.test_token);
    auto matches = std::make_shared<MatchSessionStore>(options.max_matches);
    auto games = std::make_shared<GameSessionStore>(options.max_games);
    server.registerController(std::make_shared<MatchesController>(
        matches, games, options.opponent, options.timing, options.match_window));
    server.registerController(std::make_shared<GamesController>(
        options.opponent, options.timing, games, matches));
    server.registerController(std::make_shared<RulesController>(options.timing));
    server.setCustomErrorHandler(http_error);
    server.registerBeginningAdvice([&server] {
        std::cout << "Listening on " << server.getListeners().at(0).toIpPort() << std::endl;
    });
}

} // namespace pretahovana::mock_server
