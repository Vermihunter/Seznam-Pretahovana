#include <http/client.hpp>
#include <protocol/json/training.hpp>

namespace pretahovana::http {

protocol::Account Client::me() {
    return get("/me", Access::authenticated).decode<protocol::Account>();
}

protocol::Rules Client::rules() {
    return get("/rules", Access::public_route).decode<protocol::Rules>();
}

protocol::Game Client::create_game(protocol::CreateGameRequest request) {
    if (request.level < 1 || request.level > 13) {
        throw std::invalid_argument("Training level must be between 1 and 13");
    }
    const nlohmann::json body = request; // The encoder also validates the requested side.
    return post("/games", Access::authenticated, body.dump()).decode<protocol::Game>();
}


protocol::Game Client::game(const std::string& id) {
    const auto response = get(resource_path("/games", id), Access::authenticated);
    auto game = response.decode<protocol::Game>();
    if (!game.moves || !game.think_ms || !game.created_at) {
        throw ProtocolError(response.status, "Missing game history, timing or creation timestamp");
    }
    return game;
}

protocol::Game Client::submit_move(const std::string& id, int hole, int ply) {
    const nlohmann::json body = protocol::MoveRequest{hole, ply};
    return post(resource_path("/games", id) + "/moves", Access::authenticated, body.dump()).decode<protocol::Game>();
}

} // namespace pretahovana::http
