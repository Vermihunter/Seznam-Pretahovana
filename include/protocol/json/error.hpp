#pragma once

#include <protocol/error.hpp>
#include <protocol/json/match.hpp>

namespace pretahovana::protocol {

// Encode the error in the wire format.
void to_json(nlohmann::json& j, const Error& value);

// Decode the error from the wire format.
void from_json(const nlohmann::json& j, Error& value);

} // namespace pretahovana::protocol
