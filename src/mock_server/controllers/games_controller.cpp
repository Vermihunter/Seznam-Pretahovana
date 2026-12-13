#include <mock_server/controllers/games_controller.hpp>
#include <mock_server/controllers/responses.hpp>
#include <mock_server/sessions/game_state.hpp>
#include <mock_server/sessions/game_turn.hpp>
#include <mock_server/sessions/timestamp.hpp>
#include <protocol/json/error.hpp>

#include <charconv>

namespace pretahovana::mock_server {
namespace {

// Return the same missing-session response for lookups and moves.
drogon::HttpResponsePtr unknown_game() {
    return error_response(drogon::k404NotFound, "no_game", "Unknown game ID");
}

// Decode the common JSON envelope before checking endpoint-specific fields.
std::optional<nlohmann::json> request_object(const drogon::HttpRequestPtr& req,
                                             drogon::AdviceCallback& reply) {
    auto json = nlohmann::json::parse(req->body(), nullptr, false);
    if (!json.is_object()) {
        reply(error_response(drogon::k400BadRequest, "bad_json", "Expected a JSON object"));
        return std::nullopt;
    }

    return json;
}

// Convert a completed session update into its protocol response outside the store lock.
drogon::HttpResponsePtr move_response(TurnResult result, protocol::Game state) {
    if (result == TurnResult::accepted) {
        return json_response(drogon::k200OK, state);
    }

    protocol::Error error{};
    if (result == TurnResult::illegal) {
        error.error = "hole_taken";
        error.message = "This hole is occupied";
        error.legal_moves = state.legal_moves;
        return json_response(drogon::k400BadRequest, error);
    }

    // Conflicts include the authoritative game state for client reconciliation.
    error.error = result == TurnResult::finished ? "game_over" : "wrong_ply";
    error.message =
        result == TurnResult::finished ? "Game has finished" : "Move refers to an earlier position";
    if (state.status == protocol::GameStatus::lost_on_time) {
        error.error = "lost_on_time";
        error.message = "Move deadline expired";
    }
    error.game = std::move(state);
    return json_response(drogon::k409Conflict, error);
}

// Read one bounded positive listing parameter, using the default only when absent.
std::optional<std::size_t> number_parameter(const drogon::HttpRequestPtr& req, const char* name,
                                            std::size_t fallback, std::size_t maximum) {
    const auto& params = req->getParameters();
    const auto it = params.find(name);
    if (it == params.end()) {
        return fallback;
    }
    const auto& text = it->second;
    std::size_t value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value == 0 || value > maximum) {
        return std::nullopt;
    }
    return value;
}
} // namespace

// Page through sessions in reverse creation order after expiring outstanding turns.
void GamesController::list(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply) {
    const auto count = store_->count();
    const auto limit = number_parameter(req, "limit", 100, 100);
    const auto before = number_parameter(req, "before", count + 1, count + 1);
    const auto level = number_parameter(req, "level", 0, 14);
    const auto status = req->getParameter("status");
    if (!limit || !before || !level ||
        (!status.empty() && status != "playing" && status != "finished")) {
        reply(error_response(drogon::k400BadRequest, "bad_query",
                             "Invalid game listing filter or cursor"));
        return;
    }

    auto games = nlohmann::json::array();
    nlohmann::json next = nullptr;
    for (auto number = *before - 1; number > 0; --number) {
        const auto id = std::to_string(number);
        // Build each listing row from a single locked session snapshot.
        store_->update(id, [&](GameSession& session) {
            expire_turn(session, TurnClock::now());
            if (*level && session.level != static_cast<int>(*level)) {
                return;
            }
            const bool playing = session.status == protocol::GameStatus::playing;
            if (!status.empty() && playing != (status == "playing")) {
                return;
            }
            if (games.size() == *limit) {
                next = games.back().at("id");
                return;
            }
            const bool first = session.you_are == Side::first;
            const protocol::Stones stones{
                session.board.stone_count(session.you_are),
                session.board.stone_count(first ? Side::second : Side::first)};
            nlohmann::json row = {{"id", id},
                                  {"level", session.level},
                                  {"ply", session.ply()},
                                  {"you_are", first ? "first" : "second"},
                                  {"stones", stones},
                                  {"status", session.status},
                                  {"created_at", timestamp(session.created_at)}};
            if (session.match) {
                row["match"] = *session.match;
            }
            games.push_back(std::move(row));
        });
        if (!next.is_null()) {
            break;
        }
    }
    reply(json_response(drogon::k200OK, {{"games", games}, {"next", next}}));
}

// Validate training settings before consuming a session slot.
void GamesController::create(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply) {
    const auto json = request_object(req, reply);
    if (!json) {
        return;
    }
    protocol::CreateGameRequest request{};
    try {
        request = json->get<protocol::CreateGameRequest>();
    } catch (const std::exception&) {
        const auto level = json->find("level");
        if (level == json->end() || !level->is_number_integer() || *level < 1 || *level > 13) {
            reply(error_response(drogon::k400BadRequest, "bad_level",
                                 "Training level must be an integer from 1 to 13"));
        } else {
            reply(error_response(drogon::k400BadRequest, "bad_side",
                                 "Side must be first, second or random"));
        }
        return;
    }

    auto session = start_game(request, opponent_, timing_);
    const auto result = store_->create_training_game(session);
    if (const auto* id = std::get_if<std::string>(&result)) {
        reply(json_response(drogon::k201Created, game_state(*id, session, false)));
        return;
    }

    if (std::get<TrainingGameError>(result) == TrainingGameError::quota_exhausted) {
        reply(error_response(drogon::k403Forbidden, "games_used_up",
                             "Training game budget exhausted"));
    } else {
        reply(error_response(drogon::k429TooManyRequests, "too_many_games",
                             "Active game limit reached"));
    }
}

// Return the latest session snapshot after accounting for its turn deadline.
void GamesController::get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply,
                          std::string id) {
    protocol::Game state;
    // Expiration and snapshotting happen under the same session lock.
    if (store_->update(id, [&](GameSession& session) {
            expire_turn(session, TurnClock::now());
            state = game_state(id, session, true);
        })) {
        reply(json_response(drogon::k200OK, state));
        return;
    }
    reply(unknown_game());
}

// Apply a validated move using the arrival time recorded before parsing.
void GamesController::move(const drogon::HttpRequestPtr& req, drogon::AdviceCallback&& reply,
                           std::string id) {
    const auto received = std::chrono::steady_clock::now();
    const auto json = request_object(req, reply);
    if (!json) {
        return;
    }
    for (const auto* key : {"hole", "ply"}) {
        if (!json->contains(key)) {
            reply(error_response(drogon::k400BadRequest, std::string("missing_") + key,
                                 std::string("Missing ") + key));
            return;
        }
    }
    protocol::MoveRequest request{};
    try {
        request = json->get<protocol::MoveRequest>();
    } catch (const std::exception&) {
        const auto& hole = json->at("hole");
        if (!hole.is_number_integer() || hole < 0 || hole >= board_size) {
            reply(
                error_response(drogon::k400BadRequest, "bad_hole", "Expected a hole from 0 to 36"));
        } else {
            reply(error_response(drogon::k400BadRequest, "bad_json",
                                 "Expected an integer ply from 0 to 37"));
        }
        return;
    }

    TurnResult result{};
    protocol::Game state;
    // Capture the outcome and state together; reply after releasing the session lock.
    const bool found = store_->update(id, [&](GameSession& session) {
        result = submit_turn(session, request, opponent_, received);
        state = game_state(id, session, false);
    });

    if (!found) {
        reply(unknown_game());
        return;
    }

    reply(move_response(result, std::move(state)));
}

} // namespace pretahovana::mock_server
