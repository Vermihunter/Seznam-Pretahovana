#include <http/remote_match.hpp>

namespace pretahovana::http {

MatchResult run_remote_match(const ClientConfig& config, const std::string& match_id,
                             PlayerFactory make_player) {
    auto request_game = [&](Client& client) -> GameRequest {
        try {
            auto next = client.next_game(match_id);
            if (next.match.id != match_id ||
                (next.game && (!next.game->match || next.game->match->id != match_id))) {
                throw std::invalid_argument("Game issuance response belongs to a different match");
            }
            return std::move(next.game);
        } catch (const HttpError& error) {
            if (error.status != 409 || !error.details) throw;
            if (error.details->error == "wait_for_games") return WaitForGameCompletion{};
            // The server enforces closes_at. Games already issued still have their own deadlines.
            if (error.details->error == "match_closed") return std::nullopt;
            throw;
        }
    };

    run_remote_games(config, std::move(make_player), request_game);
    Client client(config);
    return {client.match(match_id)};
}

} // namespace pretahovana::http
