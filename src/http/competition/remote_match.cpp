#include <http/competition/remote_match.hpp>

#include <deque>

namespace pretahovana::http {

namespace {

// Ask for a new game and translate the server's issuance conflicts into scheduler decisions.
GameRequest issue_game(Client& client, const std::string& match_id) {
    try {
        auto next = client.next_game(match_id);
        if (next.match.id != match_id ||
            (next.game && (!next.game->match || next.game->match->id != match_id))) {
            throw std::invalid_argument("Game issuance response belongs to a different match");
        }
        return std::move(next.game);
    } catch (const HttpError& error) {
        if (error.status != 409 || !error.details) {
            throw;
        }
        if (error.details->error == "wait_for_games") {
            return WaitForGameCompletion{};
        }
        // The server enforces closes_at. Games already issued still have their own deadlines.
        if (error.details->error == "match_closed") {
            return std::nullopt;
        }
        throw;
    }
}

} // namespace

// Recover outstanding sessions before asking the scheduler to issue new match games.
MatchResult run_remote_match(const ClientConfig& config, const std::string& match_id,
                             PlayerFactory make_player) {
    Client control(config);
    auto initial = control.match(match_id);
    if (initial.id != match_id) {
        throw std::invalid_argument("Server returned a different match");
    }
    if (initial.status == protocol::MatchStatus::finished) {
        return {std::move(initial)};
    }

    std::deque<std::string> active;
    for (const auto& entry : *initial.list) {
        if (entry.status == protocol::GameStatus::playing) {
            active.push_back(entry.game);
        }
    }

    // The scheduler serializes source calls, so each recovered ID is consumed once.
    auto request_game = [&](Client& client) -> GameRequest {
        if (!active.empty()) {
            auto game = client.game(active.front());
            if (game.id != active.front() || !game.match || game.match->id != match_id) {
                throw std::invalid_argument("Recovered game does not belong to the saved match");
            }
            active.pop_front();
            return game;
        }
        return issue_game(client, match_id);
    };

    run_remote_games(config, std::move(make_player), request_game);
    return {control.match(match_id)};
}

} // namespace pretahovana::http
