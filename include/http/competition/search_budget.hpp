#pragma once

#include <players/player.hpp>
#include <protocol/game.hpp>

namespace pretahovana::http {

/// Keep the submission reserve outside the search window. Missing timing data
/// yields an expired deadline so the caller can submit a legal fallback.
SearchLimits search_limits(const protocol::Game& game, std::chrono::milliseconds reserve);

} // namespace pretahovana::http
