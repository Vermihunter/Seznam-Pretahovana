#include <mock_server/matches_controller.hpp>
#include <mock_server/responses.hpp>
#include <mock_server/timestamp.hpp>
#include <protocol/json/error.hpp>

namespace pretahovana::mock_server {

void MatchesController::create(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    MatchSession session;
    const auto result = store_->create(session);
    if (const auto* failure = std::get_if<MatchCreationError>(&result)) {
        protocol::Error error{};
        if (*failure == MatchCreationError::in_progress) {
            error.error = "match_in_progress";
            error.message = "A match is already in progress";
            reply(json_response(drogon::k409Conflict, error));
        } else {
            error.error = "matches_used_up";
            error.message = "Match allowance exhausted";
            reply(json_response(drogon::k403Forbidden, error));
        }
        return;
    }

    protocol::Match match{};
    match.id = std::get<std::string>(result);
    match.level = 14;
    match.pairs = session.pair_count;
    match.status = session.status;
    match.games = session.games;
    match.first = session.first;
    match.second = session.second;
    match.created_at = timestamp(session.created_at);
    match.closes_at = timestamp(session.closes_at);
    reply(json_response(drogon::k201Created, match));
}

} // namespace pretahovana::mock_server
