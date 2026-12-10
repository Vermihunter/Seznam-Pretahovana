#include <mock_server/matches_controller.hpp>
#include <mock_server/responses.hpp>
#include <mock_server/match_issuance.hpp>
#include <mock_server/match_score.hpp>
#include <protocol/json/error.hpp>

namespace pretahovana::mock_server {

void MatchesController::create(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    MatchSession session;
    session.closes_at = session.created_at + match_window_;
    const auto result = store_->create(*games_, session);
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

    reply(json_response(drogon::k201Created, match_state(std::get<std::string>(result), session)));
}

void MatchesController::get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id) {
    protocol::Match state{};
    const bool found = store_->update(id, [&](MatchSession& match) {
        auto records = refresh_match_score(match, *games_, std::chrono::steady_clock::now());
        state = match_state(id, match);
        state.list = std::move(records);
    });
    if (!found) {
        protocol::Error error{};
        error.error = "no_match";
        error.message = "Unknown match ID";
        reply(json_response(drogon::k404NotFound, error));
        return;
    }
    reply(json_response(drogon::k200OK, state));
}

void MatchesController::next(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id) {
    NextGameResult result;
    const bool found = store_->update(id, [&](MatchSession& match) {
        result = issue_next_game(id, match, *games_, opponent_, timing_);
    });

    protocol::Error error{};
    if (!found) {
        error.error = "no_match";
        error.message = "Unknown match ID";
        reply(json_response(drogon::k404NotFound, error));
    } else if (const auto* next = std::get_if<protocol::Next>(&result)) {
        const auto status = next->game ? drogon::k201Created : drogon::k200OK;
        reply(json_response(status, *next));
    } else if (auto* closed = std::get_if<MatchClosed>(&result)) {
        error.error = "match_closed";
        error.message = "The match window for issuing games has closed";
        error.match = std::move(closed->match);
        reply(json_response(drogon::k409Conflict, error));
    } else if (auto* wait = std::get_if<WaitForGames>(&result)) {
        error.error = "wait_for_games";
        error.message = "Finish a pending match game before requesting another";
        error.playing = std::move(wait->playing);
        reply(json_response(drogon::k409Conflict, error));
    } else {
        error.error = "too_many_games";
        error.message = "Active game limit reached";
        reply(json_response(drogon::k429TooManyRequests, error));
    }
}

} // namespace pretahovana::mock_server
