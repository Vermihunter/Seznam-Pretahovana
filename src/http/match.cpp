#include <http/client.hpp>

namespace pretahovana::http {

protocol::Match Client::create_match() {
    return post("/matches", Access::authenticated).decode<protocol::Match>();
}

protocol::Match Client::match(const std::string& id) {
    const auto response = get(resource_path("/matches", id), Access::authenticated);
    auto match = response.decode<protocol::Match>();
    if (!match.list) throw ProtocolError(response.status, "Missing match game list");
    return match;
}

protocol::Next Client::next_game(const std::string& match_id) {
    const auto path = resource_path("/matches", match_id) + "/next";
    return post(path, Access::authenticated).decode<protocol::Next>();
}

} // namespace pretahovana::http
