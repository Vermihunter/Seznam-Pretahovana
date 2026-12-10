#include <mock_server/server.hpp>

#include <drogon/HttpAppFramework.h>
#include <mock_server/bearer_auth.hpp>
#include <mock_server/responses.hpp>
#include <mock_server/games_controller.hpp>
#include <mock_server/matches_controller.hpp>
#include <mock_server/rules_controller.hpp>

#include <iostream>

namespace pretahovana::mock_server {

void configure_server(drogon::HttpAppFramework& server, const Options& options) {
    server.addListener(options.address, options.port).setFileTypes({});
    install_bearer_auth(server, options.test_token);
    auto matches = std::make_shared<MatchSessionStore>(options.max_matches);
    server.registerController(std::make_shared<MatchesController>(matches));
    server.registerController(std::make_shared<GamesController>(
        options.opponent, options.timing, options.max_games, matches));
    server.registerController(std::make_shared<RulesController>(options.timing));
    server.setCustomErrorHandler(http_error);
    server.registerBeginningAdvice([&server] {
        std::cout << "Listening on " << server.getListeners().at(0).toIpPort() << std::endl;
    });
}

} // namespace pretahovana::mock_server
