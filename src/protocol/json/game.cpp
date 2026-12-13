#include <protocol/json/game.hpp>
#include <protocol/json/fields.hpp>

namespace pretahovana::protocol {

// Encode the side in the wire format.
void to_json(nlohmann::json& j, Side value) {
    switch (value) {
    case Side::first:
        j = "first";
        return;
    case Side::second:
        j = "second";
        return;
    }
    throw std::invalid_argument("Invalid Side");
}

// Decode the side from the wire format.
void from_json(const nlohmann::json& j, Side& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "first") {
        value = Side::first;
    } else if (text == "second") {
        value = Side::second;
    } else {
        throw std::invalid_argument("Unknown Side: " + text);
    }
}

// Encode the requested side in the wire format.
void to_json(nlohmann::json& j, RequestedSide value) {
    switch (value) {
    case RequestedSide::first:
        j = "first";
        return;
    case RequestedSide::second:
        j = "second";
        return;
    case RequestedSide::random:
        j = "random";
        return;
    }
    throw std::invalid_argument("Invalid RequestedSide");
}

// Decode the requested side from the wire format.
void from_json(const nlohmann::json& j, RequestedSide& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "first") {
        value = RequestedSide::first;
    } else if (text == "second") {
        value = RequestedSide::second;
    } else if (text == "random") {
        value = RequestedSide::random;
    } else {
        throw std::invalid_argument("Unknown RequestedSide: " + text);
    }
}

// Encode the game status in the wire format.
void to_json(nlohmann::json& j, GameStatus value) {
    switch (value) {
    case GameStatus::playing:
        j = "playing";
        return;
    case GameStatus::won:
        j = "won";
        return;
    case GameStatus::lost:
        j = "lost";
        return;
    case GameStatus::lost_on_time:
        j = "lost_on_time";
        return;
    }
    throw std::invalid_argument("Invalid GameStatus");
}

// Decode the game status from the wire format.
void from_json(const nlohmann::json& j, GameStatus& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "playing") {
        value = GameStatus::playing;
    } else if (text == "won") {
        value = GameStatus::won;
    } else if (text == "lost") {
        value = GameStatus::lost;
    } else if (text == "lost_on_time") {
        value = GameStatus::lost_on_time;
    } else {
        throw std::invalid_argument("Unknown GameStatus: " + text);
    }
}

// Encode the to move in the wire format.
void to_json(nlohmann::json& j, ToMove value) {
    switch (value) {
    case ToMove::you:
        j = "you";
        return;
    }
    throw std::invalid_argument("Invalid ToMove");
}

// Decode the to move from the wire format.
void from_json(const nlohmann::json& j, ToMove& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "you") {
        value = ToMove::you;
    } else {
        throw std::invalid_argument("Unknown ToMove: " + text);
    }
}

// Encode the create game request in the wire format.
void to_json(nlohmann::json& j, const CreateGameRequest& value) {
    j = {
        {"level", value.level},
        {"side", value.side}
    };
}

// Decode the create game request from the wire format.
void from_json(const nlohmann::json& j, CreateGameRequest& value) {
    CreateGameRequest decoded{};
    decoded.level = detail::integer(j.at("level"), "level", 1, 13);
    decoded.side = j.value("side", RequestedSide::random);
    value = std::move(decoded);
}

// Encode the stones in the wire format.
void to_json(nlohmann::json& j, const Stones& value) {
    j = {
        {"you", value.you},
        {"owl", value.owl}
    };
}

// Decode the stones from the wire format.
void from_json(const nlohmann::json& j, Stones& value) {
    Stones decoded{};
    decoded.you = detail::integer(j.at("you"), "you", 0, 37);
    decoded.owl = detail::integer(j.at("owl"), "owl", 0, 37);
    value = std::move(decoded);
}

// Encode the match reference in the wire format.
void to_json(nlohmann::json& j, const MatchReference& value) {
    j = {
        {"id", value.id},
        {"pair", value.pair}
    };
}

// Decode the match reference from the wire format.
void from_json(const nlohmann::json& j, MatchReference& value) {
    MatchReference decoded{};
    decoded.id = j.at("id").get<std::string>();
    decoded.pair = detail::integer(j.at("pair"), "pair");
    value = std::move(decoded);
}

// Encode the think ms in the wire format.
void to_json(nlohmann::json& j, const ThinkMs& value) {
    j = {
        {"total", value.total},
        {"max", value.max}
    };
}

// Decode the think ms from the wire format.
void from_json(const nlohmann::json& j, ThinkMs& value) {
    ThinkMs decoded{};
    decoded.total = detail::integer<std::int64_t>(j.at("total"), "total");
    decoded.max = detail::integer(j.at("max"), "max");
    value = std::move(decoded);
}

// Encode the game in the wire format.
void to_json(nlohmann::json& j, const Game& value) {
    j = {
        {"id", value.id},
        {"level", value.level},
        {"you_are", value.you_are},
        {"status", value.status},
        {"ply", value.ply},
        {"to_move", detail::nullable(value.to_move)},
        {"board", value.board},
        {"picture", value.picture},
        {"stones", value.stones},
        {"legal_moves", value.legal_moves},
        {"last_moves", value.last_moves}
    };
    detail::put(j, "move_limit_ms", value.move_limit_ms);
    detail::put(j, "deadline", value.deadline);
    detail::put(j, "match", value.match);
    detail::put(j, "moves", value.moves);
    detail::put(j, "think_ms", value.think_ms);
    detail::put(j, "created_at", value.created_at);
    detail::put(j, "finished_at", value.finished_at);
}

namespace {

// Read the board and move history for the current ply.
void read_position(const nlohmann::json& j, Game& decoded) {
    decoded.board = j.at("board").get<std::string>();
    decoded.picture = j.at("picture").get<std::vector<std::string>>();
    decoded.stones = j.at("stones").get<Stones>();
    decoded.legal_moves = detail::holes(j.at("legal_moves"), "legal_moves");
    decoded.last_moves = j.at("last_moves").get<std::vector<Move>>();
}

// A live game requires a move limit. Finished games can omit it.
void read_game_metadata(const nlohmann::json& j, Game& decoded) {
    const bool playing = decoded.status == GameStatus::playing;
    if (playing || j.contains("move_limit_ms")) {
        decoded.move_limit_ms = detail::integer(j.at("move_limit_ms"), "move_limit_ms");
    }
    decoded.deadline = detail::omitted<std::string>(j, "deadline");
    decoded.match = detail::omitted<MatchReference>(j, "match");
    decoded.moves = detail::omitted<std::vector<Move>>(j, "moves");
    decoded.think_ms = detail::omitted<ThinkMs>(j, "think_ms");
    decoded.created_at = detail::omitted<std::string>(j, "created_at");
    decoded.finished_at = detail::omitted<std::string>(j, "finished_at");
}

// Check the board encoding and the turn fields before publishing the decoded game.
void validate_game(const Game& decoded) {
    const bool playing = decoded.status == GameStatus::playing;
    if (decoded.board.size() != 37 || decoded.board.find_first_not_of("xo.") != std::string::npos) {
        throw std::invalid_argument("Invalid board encoding");
    }
    if (playing != decoded.to_move.has_value() || playing != decoded.deadline.has_value()) {
        throw std::invalid_argument("to_move and deadline must agree with game status");
    }
}

} // namespace

// Decode into a temporary so a rejected response leaves the caller’s game intact.
void from_json(const nlohmann::json& j, Game& value) {
    Game decoded{};
    decoded.id = j.at("id").get<std::string>();
    decoded.level = detail::integer(j.at("level"), "level", 1, 14);
    decoded.you_are = j.at("you_are").get<Side>();
    decoded.status = j.at("status").get<GameStatus>();
    decoded.ply = detail::integer(j.at("ply"), "ply", 0, 37);
    if (!j.at("to_move").is_null()) {
        decoded.to_move = j.at("to_move").get<ToMove>();
    }

    read_position(j, decoded);
    read_game_metadata(j, decoded);
    validate_game(decoded);
    value = std::move(decoded);
}

} // namespace pretahovana::protocol
