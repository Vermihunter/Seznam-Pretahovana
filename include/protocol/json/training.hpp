#pragma once

#include <protocol/json/game.hpp>
#include <protocol/training.hpp>

namespace pretahovana::protocol {

// Decode the level statistics from the wire format.
void from_json(const nlohmann::json& j, LevelStatistics& stats);

// Decode the account from the wire format.
void from_json(const nlohmann::json& j, Account& account);

// Decode the rule hole from the wire format.
void from_json(const nlohmann::json& j, RuleHole& hole);

// Decode the rules from the wire format.
void from_json(const nlohmann::json& j, Rules& rules);

} // namespace pretahovana::protocol
