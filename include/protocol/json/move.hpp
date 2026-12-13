#pragma once

#include <protocol/move.hpp>

#include <nlohmann/json.hpp>

namespace pretahovana::protocol {

// Encode the move author in the wire format.
void to_json(nlohmann::json& j, MoveAuthor value);

// Decode the move author from the wire format.
void from_json(const nlohmann::json& j, MoveAuthor& value);

// Encode the stone in the wire format.
void to_json(nlohmann::json& j, Stone value);

// Decode the stone from the wire format.
void from_json(const nlohmann::json& j, Stone& value);

// Encode the move request in the wire format.
void to_json(nlohmann::json& j, const MoveRequest& value);

// Decode the move request from the wire format.
void from_json(const nlohmann::json& j, MoveRequest& value);

// Encode the move in the wire format.
void to_json(nlohmann::json& j, const Move& value);

// Decode the move from the wire format.
void from_json(const nlohmann::json& j, Move& value);

} // namespace pretahovana::protocol
