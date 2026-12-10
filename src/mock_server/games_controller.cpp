#include <mock_server/games_controller.hpp>
#include <mock_server/responses.hpp>
#include <mock_server/game_state.hpp>
#include <core/greedy_player.hpp>
#include <core/opening.hpp>
#include <protocol/json/error.hpp>


namespace pretahovana::mock_server {
namespace {

std::vector<int> holes(Bitboard mask) {
    std::vector<int> result;
    while (mask) {
        result.push_back(std::countr_zero(mask));
        mask &= mask - 1;
    }
    return result;
}

void play(GameSession& game, Side mover, Move move, protocol::MoveAuthor author) {
    const auto stone = mover == game.you_are ? protocol::Stone::x : protocol::Stone::o;
    game.history.push_back({author, stone, move.hole, holes(game.board.captures(mover, move)), {}});
    game.board.play_unchecked(mover, move);
}

GameSession start_game(protocol::CreateGameRequest request, const std::string& opponent) {
    std::mt19937 rng(std::random_device{}());
    GameSession game;
    game.level = request.level;
    const bool second = request.side == protocol::RequestedSide::second ||
        (request.side == protocol::RequestedSide::random && std::bernoulli_distribution{}(rng));
    game.you_are = second ? Side::second : Side::first;
    Side mover = Side::first;
    for (auto move : generate_opening(rng()).moves) {
        play(game, mover, move, protocol::MoveAuthor::opening);
        mover = mover == Side::first ? Side::second : Side::first;
    }
    if (second) {
        auto choice = opponent == "greedy" ? GreedyPlayer<>{}.choose_move(game.board, mover, {})
                                           : RandomPlayer<>(rng()).choose_move(game.board, mover, {});
        play(game, mover, choice.move.value(), protocol::MoveAuthor::owl);
    }
    return game;
}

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

    auto session = start_game(request, opponent_);
    session.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    const auto id = store_.create(session);
    const auto state = game_state(id, session, false);
    reply(json_response(drogon::k201Created, state));
}

void GamesController::get(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply, std::string id) {
    if (const auto session = store_.get(id)) {
        reply(json_response(drogon::k200OK, game_state(id, *session, true)));
        return;
    }
    protocol::Error error{};
    error.error = "no_game";
    error.message = "Unknown game ID";
    reply(json_response(drogon::k404NotFound, error));
}

} // namespace pretahovana::mock_server
