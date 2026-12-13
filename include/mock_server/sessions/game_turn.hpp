#pragma once

#include <mock_server/sessions/game_session_store.hpp>

namespace pretahovana::mock_server {

struct ScheduledMatchGame;

using TurnClock = std::chrono::steady_clock;
using Now = std::function<TurnClock::time_point()>;

// Resolve a timeout at the supplied instant, including the network grace period.
void expire_turn(GameSession& game, TurnClock::time_point now);

GameSession start_game(protocol::CreateGameRequest request, const std::string& opponent,
                       MoveTiming timing = {}, const Now& now = TurnClock::now);

// Replay the scheduled pair opening from the selected client side at level 14.
GameSession start_match_game(const ScheduledMatchGame& scheduled, const std::string& opponent,
                             MoveTiming timing = {}, const Now& now = TurnClock::now);

enum class TurnResult { accepted, finished, stale, illegal };

// Validate and apply a client move and, if space remains, the opponent's reply.
TurnResult submit_turn(GameSession& game, protocol::MoveRequest request,
                       const std::string& opponent, std::chrono::steady_clock::time_point received,
                       const Now& now = TurnClock::now);

} // namespace pretahovana::mock_server
