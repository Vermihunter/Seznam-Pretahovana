#pragma once

#include <protocol/json/match.hpp>
#include <protocol/listings.hpp>

namespace pretahovana::protocol {

// Decode the game summary from the wire format.
void from_json(const nlohmann::json& j, GameSummary& g);

// Decode the game page from the wire format.
void from_json(const nlohmann::json& j, GamePage& page);

// Decode the match list from the wire format.
void from_json(const nlohmann::json& j, MatchList& list);

} // namespace pretahovana::protocol
