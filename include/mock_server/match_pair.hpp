#pragma once

#include <optional>
#include <string>

namespace pretahovana::mock_server {

// Both games share an opening. Slots are named for the client's side.
struct MatchPair {
    std::optional<std::string> as_first;
    std::optional<std::string> as_second;
};

} // namespace pretahovana::mock_server
