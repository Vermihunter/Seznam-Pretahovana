#include <mock_server/controllers/matches_controller.hpp>
#include <mock_server/controllers/responses.hpp>
#include <mock_server/sessions/match_issuance.hpp>
#include <mock_server/sessions/match_score.hpp>
#include <protocol/json/error.hpp>

namespace pretahovana::mock_server {
namespace {

// Match lookup and issuance use the same response for an unknown ID.
drogon::HttpResponsePtr unknown_match() {
    return error_response(drogon::k404NotFound, "no_match", "Unknown match ID");
}

} // namespace

// List the most recent matches first with their current scores.
void MatchesController::list(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    auto matches = nlohmann::json::array();
    for (auto number = store_->count(); number > 0; --number) {
        const auto id = std::to_string(number);
        store_->update(id, [&](MatchSession& session) {
            refresh_match_score(session, *games_, std::chrono::steady_clock::now());
            matches.push_back(match_state(id, session));
        });
    }
    reply(json_response(drogon::k200OK,
                        {{"matches", matches}, {"max_matches", store_->allowance()}}));
}

// Reserve a match and report the reason when creation is refused.
void MatchesController::create(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    MatchSession session;
    session.closes_at = session.created_at + match_window_;
    const auto result = store_->create(*games_, session);
    if (const auto* failure = std::get_if<MatchCreationError>(&result)) {
        if (*failure == MatchCreationError::in_progress) {
            reply(error_response(drogon::k409Conflict, "match_in_progress",
                                 "A match is already in progress"));
        } else {
            reply(error_response(drogon::k403Forbidden, "matches_used_up",
                                 "Match allowance exhausted"));
        }
        return;
    }

    reply(json_response(drogon::k201Created, match_state(std::get<std::string>(result), session)));
}

// Return a match snapshot including its issued games.
void MatchesController::get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply,
                            std::string id) {
    protocol::Match state{};
    const bool found = store_->update(id, [&](MatchSession& match) {
        auto records = refresh_match_score(match, *games_, std::chrono::steady_clock::now());
        state = match_state(id, match);
        state.list = std::move(records);
    });
    if (!found) {
        reply(unknown_match());
        return;
    }
    reply(json_response(drogon::k200OK, state));
}

// Issue the next game or return the state needed to resume the match.
void MatchesController::next(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply,
                             std::string id) {
    NextGameResult result;
    const bool found = store_->update(id, [&](MatchSession& match) {
        result = issue_next_game(id, match, *games_, opponent_, timing_);
    });

    if (!found) {
        reply(unknown_match());
    } else if (const auto* next = std::get_if<protocol::Next>(&result)) {
        const auto status = next->game ? drogon::k201Created : drogon::k200OK;
        reply(json_response(status, *next));
    } else if (auto* closed = std::get_if<MatchClosed>(&result)) {
        protocol::Error error{};
        error.error = "match_closed";
        error.message = "The match window for issuing games has closed";
        error.match = std::move(closed->match);
        reply(json_response(drogon::k409Conflict, error));
    } else if (auto* wait = std::get_if<WaitForGames>(&result)) {
        protocol::Error error{};
        error.error = "wait_for_games";
        error.message = "Finish a pending match game before requesting another";
        error.playing = std::move(wait->playing);
        reply(json_response(drogon::k409Conflict, error));
    } else {
        reply(error_response(drogon::k429TooManyRequests, "too_many_games",
                             "Active game limit reached"));
    }
}

} // namespace pretahovana::mock_server
