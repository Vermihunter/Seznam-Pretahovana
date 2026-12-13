#pragma once

#include <protocol/game.hpp>
#include <protocol/json/move.hpp>

namespace pretahovana::protocol {

// Encode the side in the wire format.
void to_json(nlohmann::json& j, Side value);

// Decode the side from the wire format.
void from_json(const nlohmann::json& j, Side& value);

// Encode the requested side in the wire format.
void to_json(nlohmann::json& j, RequestedSide value);

// Decode the requested side from the wire format.
void from_json(const nlohmann::json& j, RequestedSide& value);

// Encode the game status in the wire format.
void to_json(nlohmann::json& j, GameStatus value);

// Decode the game status from the wire format.
void from_json(const nlohmann::json& j, GameStatus& value);

// Encode the to move in the wire format.
void to_json(nlohmann::json& j, ToMove value);

// Decode the to move from the wire format.
void from_json(const nlohmann::json& j, ToMove& value);

// Encode the create game request in the wire format.
void to_json(nlohmann::json& j, const CreateGameRequest& value);

// Decode the create game request from the wire format.
void from_json(const nlohmann::json& j, CreateGameRequest& value);

// Encode the stones in the wire format.
void to_json(nlohmann::json& j, const Stones& value);

// Decode the stones from the wire format.
void from_json(const nlohmann::json& j, Stones& value);

// Encode the match reference in the wire format.
void to_json(nlohmann::json& j, const MatchReference& value);

// Decode the match reference from the wire format.
void from_json(const nlohmann::json& j, MatchReference& value);

// Encode the think ms in the wire format.
void to_json(nlohmann::json& j, const ThinkMs& value);

// Decode the think ms from the wire format.
void from_json(const nlohmann::json& j, ThinkMs& value);

// Encode the game in the wire format.
void to_json(nlohmann::json& j, const Game& value);

// Decode the game from the wire format.
void from_json(const nlohmann::json& j, Game& value);

} // namespace pretahovana::protocol
