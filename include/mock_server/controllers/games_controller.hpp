#pragma once

#include <mock_server/middleware/move_fault_middleware.hpp>
#include <mock_server/middleware/network_delay_middleware.hpp>
#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session_store.hpp>

#include <drogon/HttpController.h>

#include <memory>

namespace pretahovana::mock_server {

class GamesController final : public drogon::HttpController<GamesController, false> {
public:
    GamesController(std::string opponent, MoveTiming timing,
                    std::shared_ptr<GameSessionStore> games,
                    std::shared_ptr<const MatchSessionStore> matches)
        : store_(std::move(games)), opponent_(std::move(opponent)), timing_(timing),
          matches_(std::move(matches)) {}

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(GamesController::me, "/me", drogon::Get, NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(GamesController::list, "/games", drogon::Get,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(GamesController::create, "/games", drogon::Post,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(GamesController::get, "/games/{1}", drogon::Get,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(GamesController::move, "/games/{1}/moves", drogon::Post,
                  NetworkDelayMiddleware::classTypeName(), MoveFaultMiddleware::classTypeName());
    METHOD_LIST_END

    void me(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply);
    void list(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply);
    void create(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply);
    void get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id);
    void move(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply, std::string id);

private:
    std::shared_ptr<GameSessionStore> store_;
    std::string opponent_;
    MoveTiming timing_;
    std::shared_ptr<const MatchSessionStore> matches_;
};

} // namespace pretahovana::mock_server
