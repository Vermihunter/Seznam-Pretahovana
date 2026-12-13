#pragma once

#include <mock_server/middleware/network_delay_middleware.hpp>
#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session_store.hpp>

#include <drogon/HttpController.h>

#include <memory>

namespace pretahovana::mock_server {

class MatchesController final : public drogon::HttpController<MatchesController, false> {
public:
    MatchesController(std::shared_ptr<MatchSessionStore> store,
                      std::shared_ptr<GameSessionStore> games, std::string opponent,
                      MoveTiming timing, std::chrono::milliseconds match_window)
        : store_(std::move(store)), games_(std::move(games)), opponent_(std::move(opponent)),
          timing_(timing), match_window_(match_window) {}

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(MatchesController::list, "/matches", drogon::Get,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(MatchesController::create, "/matches", drogon::Post,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(MatchesController::next, "/matches/{1}/next", drogon::Post,
                  NetworkDelayMiddleware::classTypeName());
    ADD_METHOD_TO(MatchesController::get, "/matches/{1}", drogon::Get,
                  NetworkDelayMiddleware::classTypeName());
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply);
    void create(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply);

    void get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id);
    void next(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id);

private:
    std::shared_ptr<MatchSessionStore> store_;
    std::shared_ptr<GameSessionStore> games_;
    std::string opponent_;
    MoveTiming timing_;
    std::chrono::milliseconds match_window_;
};

} // namespace pretahovana::mock_server
