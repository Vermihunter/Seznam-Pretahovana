#include <mock_server/sessions/match_schedule.hpp>

namespace pretahovana::mock_server {

std::optional<ScheduledMatchGame>
next_match_game(const MatchSession& match,
                const std::function<bool(const std::string&)>& is_finished) {
    if (match.status == protocol::MatchStatus::finished) {
        return std::nullopt;
    }

    std::optional<ScheduledMatchGame> next_new_pair;
    for (int index = 0; index < MatchSession::pair_count; ++index) {
        const auto& pair = match.pairs[index];
        const bool client_starts = index % 2 == 0;
        const auto& first_game = client_starts ? pair.as_first : pair.as_second;
        const auto& return_game = client_starts ? pair.as_second : pair.as_first;
        const auto seed = match.opening_seed + index;

        if (return_game)
            continue;
        if (first_game && is_finished(*first_game)) {
            const Side side = client_starts ? Side::second : Side::first;
            return ScheduledMatchGame{index, side, seed};
        }
        if (!first_game && !next_new_pair) {
            const Side side = client_starts ? Side::first : Side::second;
            next_new_pair = ScheduledMatchGame{index, side, seed};
        }
    }
    return next_new_pair;
}

} // namespace pretahovana::mock_server
