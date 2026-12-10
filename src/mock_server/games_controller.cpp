#include <mock_server/games_controller.hpp>
#include <mock_server/responses.hpp>
#include <mock_server/game_state.hpp>
#include <mock_server/game_turn.hpp>
#include <protocol/json/error.hpp>


namespace pretahovana::mock_server {
namespace {

drogon::HttpResponsePtr bad_request(std::string code, std::string message) {
    protocol::Error error{};
    error.error = std::move(code);
    error.message = std::move(message);
    return json_response(drogon::k400BadRequest, error);
}
} // namespace

void GamesController::create(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply) {
    const auto json = nlohmann::json::parse(req->body(), nullptr, false);
    if (!json.is_object()) {
        reply(bad_request("bad_json", "Expected a JSON object"));
        return;
    }
    protocol::CreateGameRequest request{};
    try {
        request = json.get<protocol::CreateGameRequest>();
    } catch (const std::exception&) {
        const auto level = json.find("level");
        if (level == json.end() || !level->is_number_integer() || *level < 1 || *level > 13)
            reply(bad_request("bad_level", "Training level must be an integer from 1 to 13"));
        else
            reply(bad_request("bad_side", "Side must be first, second or random"));
        return;
    }

    auto session = start_game(request, opponent_, timing_);
    const auto result = store_->create_training_game(session);
    if (const auto* id = std::get_if<std::string>(&result)) {
        reply(json_response(drogon::k201Created, game_state(*id, session, false)));
        return;
    }

    protocol::Error error{};
    if (std::get<TrainingGameError>(result) == TrainingGameError::quota_exhausted) {
        error.error = "games_used_up";
        error.message = "Training game budget exhausted";
        reply(json_response(drogon::k403Forbidden, error));
    } else {
        error.error = "too_many_games";
        error.message = "Active game limit reached";
        reply(json_response(drogon::k429TooManyRequests, error));
    }
}

void GamesController::get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id) {
    protocol::Game state;
    if (store_->update(id, [&](GameSession& session) {
        expire_turn(session, TurnClock::now());
        state = game_state(id, session, true);
    })) {
        reply(json_response(drogon::k200OK, state));
        return;
    }
    protocol::Error error{};
    error.error = "no_game";
    error.message = "Unknown game ID";
    reply(json_response(drogon::k404NotFound, error));
}

void GamesController::move(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply, std::string id) {
    const auto received = std::chrono::steady_clock::now();
    const auto json = nlohmann::json::parse(req->body(), nullptr, false);
    if (!json.is_object()) {
        reply(bad_request("bad_json", "Expected a JSON object"));
        return;
    }
    for (const auto* key : {"hole", "ply"}) {
        if (!json.contains(key)) {
            reply(bad_request(std::string("missing_") + key, std::string("Missing ") + key));
            return;
        }
    }
    protocol::MoveRequest request{};
    try {
        request = json.get<protocol::MoveRequest>();
    } catch (const std::exception&) {
        const auto& hole = json.at("hole");
        if (!hole.is_number_integer() || hole < 0 || hole >= board_size)
            reply(bad_request("bad_hole", "Expected a hole from 0 to 36"));
        else
            reply(bad_request("bad_json", "Expected an integer ply from 0 to 37"));
        return;
    }

    TurnResult result{};
    protocol::Game state;
    const bool found = store_->update(id, [&](GameSession& session) {
        result = submit_turn(session, request, opponent_, received);
        state = game_state(id, session, false);
    });

    protocol::Error error{};
    if (!found) {
        error.error = "no_game";
        error.message = "Unknown game ID";
        reply(json_response(drogon::k404NotFound, error));
    } else if (result == TurnResult::accepted) {
        reply(json_response(drogon::k200OK, state));
    } else if (result == TurnResult::illegal) {
        error.error = "hole_taken";
        error.message = "This hole is occupied";
        error.legal_moves = state.legal_moves;
        reply(json_response(drogon::k400BadRequest, error));
    } else {
        error.error = result == TurnResult::finished ? "game_over" : "wrong_ply";
        error.message = result == TurnResult::finished ? "Game has finished" : "Move refers to an earlier position";
        if (state.status == protocol::GameStatus::lost_on_time) {
            error.error = "lost_on_time";
            error.message = "Move deadline expired";
        }
        error.game = std::move(state);
        reply(json_response(drogon::k409Conflict, error));
    }
}

} // namespace pretahovana::mock_server
