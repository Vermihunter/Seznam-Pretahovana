#include "reconciliation.hpp"
#include <http/client/client.hpp>
#include <protocol/json/training.hpp>

namespace pretahovana::http {

namespace {

bool matches_request(int level, protocol::Side side, const protocol::CreateGameRequest& request) {
    if (level != request.level)
        return false;
    if (request.side == protocol::RequestedSide::random)
        return true;
    return (side == protocol::Side::first) == (request.side == protocol::RequestedSide::first);
}

Ids training_ids(Client& client, const protocol::CreateGameRequest& request) {
    Ids ids;
    std::set<std::string> seen_cursors;
    std::optional<std::string> cursor;
    do {
        const auto page = client.games(100, cursor, request.level);
        for (const auto& game : page.games) {
            if (!game.match && matches_request(game.level, game.you_are, request))
                ids.insert(game.id);
        }
        cursor = page.next;
        if (cursor && !seen_cursors.insert(*cursor).second) {
            throw std::runtime_error("Repeated game listing cursor");
        }
    } while (cursor);
    return ids;
}

} // namespace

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
    const auto before = training_ids(*this, request);
    return reconcile_submission(
        [&] { return post("/games", Access::authenticated, body.dump()).decode<protocol::Game>(); },
        [&] {
            const auto id = unique_new_id(before, training_ids(*this, request));
            auto recovered = game(id);
            if (recovered.id != id || recovered.match ||
                !matches_request(recovered.level, recovered.you_are, request)) {
                throw std::runtime_error("Ambiguous creation: game details do not match request");
            }
            return recovered;
        });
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
    return post(resource_path("/games", id) + "/moves", Access::authenticated, body.dump())
        .decode<protocol::Game>();
}

} // namespace pretahovana::http
