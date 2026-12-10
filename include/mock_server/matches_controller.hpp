#pragma once

#include <mock_server/match_session_store.hpp>
#include <drogon/HttpController.h>
#include <memory>

namespace pretahovana::mock_server {

class MatchesController final : public drogon::HttpController<MatchesController, false> {
public:
    explicit MatchesController(std::shared_ptr<MatchSessionStore> store) : store_(std::move(store)) {}

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(MatchesController::create, "/matches", drogon::Post);
    METHOD_LIST_END

    void create(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply);

private:
    std::shared_ptr<MatchSessionStore> store_;
};

} // namespace pretahovana::mock_server
