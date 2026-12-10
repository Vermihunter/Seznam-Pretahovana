#include <mock_server/match_score.hpp>

namespace pretahovana::mock_server {
namespace {

void score_finished_game(protocol::MatchSide& side, const GameOutcome& result) {
    ++side.games;
    side.stones += result.stones;
    if (result.status == protocol::GameStatus::won) ++side.won;
    if (result.status == protocol::GameStatus::lost_on_time) ++side.lost_on_time;
    side.avg_stones = static_cast<double>(side.stones) / side.games;
}

} // namespace

std::vector<std::string> refresh_match_score(MatchSession& match, GameSessionStore& games,
                                              std::chrono::steady_clock::time_point now) {
    std::vector<std::string> playing;
    protocol::MatchSide first{};
    protocol::MatchSide second{};
    auto record = [&](const std::optional<std::string>& id, protocol::MatchSide& side) {
        if (!id) return;
        const auto result = games.outcome(*id, now);
        if (result.status == protocol::GameStatus::playing) {
            playing.push_back(*id);
        } else {
            score_finished_game(side, result);
        }
    };
    for (const auto& pair : match.pairs) {
        record(pair.as_first, first);
        record(pair.as_second, second);
    }

    match.first = first;
    match.second = second;
    match.games.finished = first.games + second.games;
    match.games.playing = static_cast<int>(playing.size());
    match.games.issued = match.games.finished + match.games.playing;
    return playing;
}

} // namespace pretahovana::mock_server
