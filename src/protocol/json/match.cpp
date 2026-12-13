#include <protocol/json/match.hpp>
#include <protocol/json/fields.hpp>

namespace pretahovana::protocol {

// Encode the match status in the wire format.
void to_json(nlohmann::json& j, MatchStatus value) {
    switch (value) {
    case MatchStatus::playing:
        j = "playing";
        return;
    case MatchStatus::finished:
        j = "finished";
        return;
    }
    throw std::invalid_argument("Invalid MatchStatus");
}

// Decode the match status from the wire format.
void from_json(const nlohmann::json& j, MatchStatus& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "playing") {
        value = MatchStatus::playing;
    } else if (text == "finished") {
        value = MatchStatus::finished;
    } else {
        throw std::invalid_argument("Unknown MatchStatus: " + text);
    }
}

// Encode the match games in the wire format.
void to_json(nlohmann::json& j, const MatchGames& value) {
    j = {
        {"total", value.total},
        {"issued", value.issued},
        {"finished", value.finished},
        {"playing", value.playing}
    };
}

// Decode the match games from the wire format.
void from_json(const nlohmann::json& j, MatchGames& value) {
    MatchGames decoded{};
    decoded.total = detail::integer(j.at("total"), "total");
    decoded.issued = detail::integer(j.at("issued"), "issued");
    decoded.finished = detail::integer(j.at("finished"), "finished");
    decoded.playing = detail::integer(j.at("playing"), "playing");
    value = std::move(decoded);
}

// Encode the match side in the wire format.
void to_json(nlohmann::json& j, const MatchSide& value) {
    j = {
        {"games", value.games},
        {"won", value.won},
        {"lost_on_time", value.lost_on_time},
        {"stones", value.stones},
        {"avg_stones", detail::nullable(value.avg_stones)}
    };
}

// Decode the match side from the wire format.
void from_json(const nlohmann::json& j, MatchSide& value) {
    MatchSide decoded{};
    decoded.games = detail::integer(j.at("games"), "games");
    decoded.won = detail::integer(j.at("won"), "won");
    decoded.lost_on_time = detail::integer(j.at("lost_on_time"), "lost_on_time");
    decoded.stones = detail::integer(j.at("stones"), "stones");
    const auto& average = j.at("avg_stones");
    if (!average.is_null()) {
        if (!average.is_number()) {
            throw std::invalid_argument("avg_stones must be a number or null");
        }
        decoded.avg_stones = average.get<double>();
    }
    value = std::move(decoded);
}

// Encode the match game in the wire format.
void to_json(nlohmann::json& j, const MatchGame& value) {
    j = {
        {"pair", value.pair},
        {"game", value.game},
        {"you_are", value.you_are},
        {"status", value.status},
        {"stones", detail::nullable(value.stones)}
    };
}

// Decode the match game from the wire format.
void from_json(const nlohmann::json& j, MatchGame& value) {
    MatchGame decoded{};
    decoded.pair = detail::integer(j.at("pair"), "pair");
    decoded.game = j.at("game").get<std::string>();
    decoded.you_are = j.at("you_are").get<Side>();
    decoded.status = j.at("status").get<GameStatus>();
    if (!j.at("stones").is_null()) {
        decoded.stones = detail::integer(j.at("stones"), "stones");
    }
    value = std::move(decoded);
}

// Encode the match in the wire format.
void to_json(nlohmann::json& j, const Match& value) {
    j = {
        {"id", value.id},
        {"level", value.level},
        {"pairs", value.pairs},
        {"status", value.status},
        {"games", value.games},
        {"first", value.first},
        {"second", value.second},
        {"stones", value.stones},
        {"created_at", value.created_at},
        {"closes_at", value.closes_at}
    };
    detail::put(j, "finished_at", value.finished_at);
    detail::put(j, "list", value.list);
}

// Decode the match from the wire format.
void from_json(const nlohmann::json& j, Match& value) {
    Match decoded{};
    decoded.id = j.at("id").get<std::string>();
    decoded.level = detail::integer(j.at("level"), "level", 1, 14);
    decoded.pairs = detail::integer(j.at("pairs"), "pairs");
    decoded.status = j.at("status").get<MatchStatus>();
    decoded.games = j.at("games").get<MatchGames>();
    decoded.first = j.at("first").get<MatchSide>();
    decoded.second = j.at("second").get<MatchSide>();
    decoded.stones = detail::integer(j.at("stones"), "stones");
    decoded.created_at = j.at("created_at").get<std::string>();
    decoded.closes_at = j.at("closes_at").get<std::string>();
    decoded.finished_at = detail::omitted<std::string>(j, "finished_at");
    decoded.list = detail::omitted<std::vector<MatchGame>>(j, "list");
    value = std::move(decoded);
}

// Encode the next in the wire format.
void to_json(nlohmann::json& j, const Next& value) {
    j = {
        {"game", detail::nullable(value.game)},
        {"match", value.match}
    };
}

// Decode the next from the wire format.
void from_json(const nlohmann::json& j, Next& value) {
    Next decoded{};
    if (!j.at("game").is_null()) {
        decoded.game = j.at("game").get<Game>();
    }
    decoded.match = j.at("match").get<Match>();
    value = std::move(decoded);
}

} // namespace pretahovana::protocol
