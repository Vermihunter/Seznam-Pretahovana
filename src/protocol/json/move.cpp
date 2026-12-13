#include <protocol/json/move.hpp>
#include <protocol/json/fields.hpp>

namespace pretahovana::protocol {

// Encode the move author in the wire format.
void to_json(nlohmann::json& j, MoveAuthor value) {
    switch (value) {
    case MoveAuthor::opening:
        j = "opening";
        return;
    case MoveAuthor::you:
        j = "you";
        return;
    case MoveAuthor::owl:
        j = "owl";
        return;
    }
    throw std::invalid_argument("Invalid MoveAuthor");
}

// Decode the move author from the wire format.
void from_json(const nlohmann::json& j, MoveAuthor& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "opening") {
        value = MoveAuthor::opening;
    } else if (text == "you") {
        value = MoveAuthor::you;
    } else if (text == "owl") {
        value = MoveAuthor::owl;
    } else {
        throw std::invalid_argument("Unknown MoveAuthor: " + text);
    }
}

// Encode the stone in the wire format.
void to_json(nlohmann::json& j, Stone value) {
    switch (value) {
    case Stone::x:
        j = "x";
        return;
    case Stone::o:
        j = "o";
        return;
    }
    throw std::invalid_argument("Invalid Stone");
}

// Decode the stone from the wire format.
void from_json(const nlohmann::json& j, Stone& value) {
    const auto& text = j.get_ref<const std::string&>();
    if (text == "x") {
        value = Stone::x;
    } else if (text == "o") {
        value = Stone::o;
    } else {
        throw std::invalid_argument("Unknown Stone: " + text);
    }
}

// Encode the move request in the wire format.
void to_json(nlohmann::json& j, const MoveRequest& value) {
    j = {
        {"hole", value.hole},
        {"ply", value.ply}
    };
}

// Decode the move request from the wire format.
void from_json(const nlohmann::json& j, MoveRequest& value) {
    MoveRequest decoded{};
    decoded.hole = detail::integer(j.at("hole"), "hole", 0, 36);
    decoded.ply = detail::integer(j.at("ply"), "ply", 0, 37);
    value = std::move(decoded);
}

// Encode the move in the wire format.
void to_json(nlohmann::json& j, const Move& value) {
    j = {
        {"by", value.by},
        {"stone", value.stone},
        {"hole", value.hole},
        {"flipped", value.flipped}
    };
    detail::put(j, "ms", value.ms);
}

// Decode the move from the wire format.
void from_json(const nlohmann::json& j, Move& value) {
    Move decoded{};
    decoded.by = j.at("by").get<MoveAuthor>();
    decoded.stone = j.at("stone").get<Stone>();
    decoded.hole = detail::integer(j.at("hole"), "hole", 0, 36);
    decoded.flipped = detail::holes(j.at("flipped"), "flipped");
    if (j.contains("ms")) {
        decoded.ms = detail::integer(j.at("ms"), "ms");
    }
    value = std::move(decoded);
}

} // namespace pretahovana::protocol
