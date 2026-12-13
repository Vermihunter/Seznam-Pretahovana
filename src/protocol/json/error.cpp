#include <protocol/json/error.hpp>
#include <protocol/json/fields.hpp>

namespace pretahovana::protocol {

// Encode the error in the wire format.
void to_json(nlohmann::json& j, const Error& value) {
    j = {
        {"error", value.error},
        {"message", value.message}
    };
    detail::put(j, "game", value.game);
    detail::put(j, "legal_moves", value.legal_moves);
    detail::put(j, "playing", value.playing);
    detail::put(j, "match", value.match);
}

// Decode the error from the wire format.
void from_json(const nlohmann::json& j, Error& value) {
    Error decoded{};
    decoded.error = j.at("error").get<std::string>();
    decoded.message = j.at("message").get<std::string>();
    decoded.game = detail::omitted<Game>(j, "game");
    if (j.contains("legal_moves")) {
        decoded.legal_moves = detail::holes(j.at("legal_moves"), "legal_moves");
    }
    decoded.playing = detail::omitted<std::vector<std::string>>(j, "playing");
    decoded.match = detail::omitted<Match>(j, "match");
    value = std::move(decoded);
}

} // namespace pretahovana::protocol
