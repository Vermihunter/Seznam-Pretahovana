#include <protocol/json/listings.hpp>
#include <protocol/json/fields.hpp>

namespace pretahovana::protocol {

// Decode the game summary from the wire format.
void from_json(const nlohmann::json& j, GameSummary& g) {
    j.at("id").get_to(g.id);
    g.level = detail::integer(j.at("level"), "level", 1, 14);
    j.at("you_are").get_to(g.you_are);
    j.at("status").get_to(g.status);
    g.ply = detail::integer(j.at("ply"), "ply", 0, 37);
    j.at("stones").get_to(g.stones);
    j.at("created_at").get_to(g.created_at);
    g.match = detail::omitted<MatchReference>(j, "match");
}

// Decode the game page from the wire format.
void from_json(const nlohmann::json& j, GamePage& page) {
    j.at("games").get_to(page.games);
    const auto& cursor = j.at("next");
    page.next = cursor.is_null() ? std::optional<std::string>{} : cursor.get<std::string>();
}

// Decode the match list from the wire format.
void from_json(const nlohmann::json& j, MatchList& list) {
    j.at("matches").get_to(list.matches);
    list.max_matches = detail::integer(j.at("max_matches"), "max_matches");
}
} // namespace pretahovana::protocol
