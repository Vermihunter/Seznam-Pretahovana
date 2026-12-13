#pragma once

#include <http/competition/remote_match.hpp>

#include <filesystem>

namespace pretahovana::http {

// Create a match and save its ID before returning. Use a fresh checkpoint path.
protocol::Match create_saved_match(Client& client, const std::filesystem::path& checkpoint);

// Reopen the saved match and play from the server's current positions.
MatchResult resume_saved_match(const ClientConfig& config, const std::filesystem::path& checkpoint,
                               PlayerFactory make_player);

} // namespace pretahovana::http
