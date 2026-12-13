#include <mock_server/sessions/match_score.hpp>

namespace pretahovana::mock_server {
namespace {

void score_finished_game(protocol::MatchSide& side, const GameOutcome& result) {
    ++side.games;
    side.stones += result.stones;
    if (result.status == protocol::GameStatus::won)
        ++side.won;
    if (result.status == protocol::GameStatus::lost_on_time)
        ++side.lost_on_time;
    side.avg_stones = static_cast<double>(side.stones) / side.games;
}

} // namespace

std::vector<protocol::MatchGame> refresh_match_score(MatchSession& match, GameSessionStore& games,
                                                     std::chrono::steady_clock::time_point now) {
    std::vector<protocol::MatchGame> records;
    protocol::MatchSide first{};
    protocol::MatchSide second{};
    auto record = [&](int index, protocol::Side side, const std::optional<std::string>& id) {
        if (!id)
            return;
        const auto result = games.outcome(*id, now);
        protocol::MatchGame game{index, *id, side, result.status, std::nullopt};
        if (result.status != protocol::GameStatus::playing) {
            game.stones = result.stones;
            score_finished_game(side == protocol::Side::first ? first : second, result);
        }
        records.push_back(std::move(game));
    };

    for (int index = 0; index < MatchSession::pair_count; ++index) {
        const auto& pair = match.pairs[index];
        // Within each pair, list the opening game before the return game.
        if (index % 2 == 0) {
            record(index, protocol::Side::first, pair.as_first);
            record(index, protocol::Side::second, pair.as_second);
        } else {
            record(index, protocol::Side::second, pair.as_second);
            record(index, protocol::Side::first, pair.as_first);
        }
    }

    match.first = first;
    match.second = second;
    match.games.finished = first.games + second.games;
    match.games.issued = static_cast<int>(records.size());
    match.games.playing = match.games.issued - match.games.finished;
    const bool all_played = match.games.finished == match.games.total;
    const bool closed_and_idle = match.issue_window_closed() && match.games.playing == 0;
    if (match.status == protocol::MatchStatus::playing && (all_played || closed_and_idle)) {
        match.status = protocol::MatchStatus::finished;
        match.finished_at = MatchSession::Clock::now();
    }
    return records;
}

} // namespace pretahovana::mock_server
