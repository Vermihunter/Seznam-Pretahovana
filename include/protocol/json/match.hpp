#pragma once

#include <protocol/match.hpp>
#include <protocol/json/game.hpp>

namespace pretahovana::protocol {

// Encode the match status in the wire format.
void to_json(nlohmann::json& j, MatchStatus value);

// Decode the match status from the wire format.
void from_json(const nlohmann::json& j, MatchStatus& value);

// Encode the match games in the wire format.
void to_json(nlohmann::json& j, const MatchGames& value);

// Decode the match games from the wire format.
void from_json(const nlohmann::json& j, MatchGames& value);

// Encode the match side in the wire format.
void to_json(nlohmann::json& j, const MatchSide& value);

// Decode the match side from the wire format.
void from_json(const nlohmann::json& j, MatchSide& value);

// Encode the match game in the wire format.
void to_json(nlohmann::json& j, const MatchGame& value);

// Decode the match game from the wire format.
void from_json(const nlohmann::json& j, MatchGame& value);

// Encode the match in the wire format.
void to_json(nlohmann::json& j, const Match& value);

// Decode the match from the wire format.
void from_json(const nlohmann::json& j, Match& value);

// Encode the next in the wire format.
void to_json(nlohmann::json& j, const Next& value);

// Decode the next from the wire format.
void from_json(const nlohmann::json& j, Next& value);

} // namespace pretahovana::protocol
