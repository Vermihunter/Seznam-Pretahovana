#include <mock_server/games_controller.hpp>
#include <mock_server/responses.hpp>
#include <core/board_render.hpp>
#include <core/greedy_player.hpp>
#include <core/opening.hpp>
#include <protocol/json/error.hpp>

#include <sstream>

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
    const bool first = session.you_are == Side::first;
    protocol::Game state{};
    state.level = session.level;
    state.you_are = first ? protocol::Side::first : protocol::Side::second;
    state.status = session.status;
    state.ply = session.ply();
    state.to_move = protocol::ToMove::you;
    state.board = encode_board(session.board, session.you_are);
    std::istringstream picture(render_board(session.board, session.you_are));
    for (std::string row; std::getline(picture, row);) state.picture.push_back(row);
    state.stones = {session.board.stone_count(session.you_are),
                    session.board.stone_count(first ? Side::second : Side::first)};
    state.legal_moves = holes(session.board.legal_moves());
    state.last_moves = session.history;
    constexpr auto budget = std::chrono::seconds(5);
    state.move_limit_ms = std::chrono::duration_cast<std::chrono::milliseconds>(budget).count();
    state.deadline = trantor::Date::now().after(budget.count()).toCustomFormattedString("%Y-%m-%dT%H:%M:%S", true) + "Z";
    session.deadline = std::chrono::steady_clock::now() + budget;
    state.id = store_.create(std::move(session));
    reply(json_response(drogon::k201Created, state));
}

} // namespace pretahovana::mock_server
