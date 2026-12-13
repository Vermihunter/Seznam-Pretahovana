#pragma once

#include <mock_server/sessions/match_pair.hpp>
#include <protocol/match.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <random>

namespace pretahovana::mock_server {

// Stored under its match ID. Pair indices are zero-based, as in the API.
struct MatchSession {
    static constexpr auto default_issue_window = std::chrono::minutes(100);
    static constexpr int pair_count = 50;
    // Pair i uses opening_seed + i for both games.
    std::uint32_t opening_seed = std::random_device{}();
    std::array<MatchPair, pair_count> pairs;
    protocol::MatchStatus status = protocol::MatchStatus::playing;
    protocol::MatchGames games{2 * pair_count, 0, 0, 0};

    protocol::MatchSide first{};
    protocol::MatchSide second{};

    using Clock = std::chrono::system_clock;
    Clock::time_point created_at = Clock::now();
    Clock::time_point closes_at = created_at + default_issue_window;
    std::optional<Clock::time_point> finished_at;

    bool issue_window_closed() const {
        return Clock::now() >= closes_at;
    }
};

} // namespace pretahovana::mock_server
