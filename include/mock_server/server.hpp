#pragma once

#include <mock_server/middleware/move_fault.hpp>
#include <mock_server/middleware/network_delay.hpp>
#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session.hpp>

#include <cstdint>
#include <string>

namespace drogon {
class HttpAppFramework;
}

namespace pretahovana::mock_server {

struct Options {
    std::string address = "127.0.0.1";
    std::uint16_t port = 8080;
    std::string opponent = "greedy";
    MoveTiming timing;
    NetworkDelayConfig network_delay;
    std::vector<MoveFault> move_faults;
    std::chrono::milliseconds match_window = MatchSession::default_issue_window;
    unsigned max_matches = 1;
    unsigned max_games = GameSessionStore::default_training_budget;
    std::string test_token = "local-test-token";
};

void configure_server(drogon::HttpAppFramework& server, const Options& options);

} // namespace pretahovana::mock_server
