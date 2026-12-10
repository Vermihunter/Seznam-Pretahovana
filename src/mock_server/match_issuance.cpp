#include <mock_server/match_issuance.hpp>
#include <mock_server/game_state.hpp>
#include <mock_server/game_turn.hpp>
#include <mock_server/match_schedule.hpp>
#include <mock_server/timestamp.hpp>

#include <algorithm>

namespace pretahovana::mock_server {
namespace {

// Rebuild progress from the authoritative games so repeated polls never count a result twice.
std::vector<std::string> refresh_progress(MatchSession& match, GameSessionStore& games) {
    std::vector<std::string> playing;
    match.first = {};
    match.second = {};
    match.games = {2 * MatchSession::pair_count, 0, 0, 0};
    const auto now = TurnClock::now();
    auto record = [&](const std::optional<std::string>& id, protocol::MatchSide& side) {
        if (!id) return;
        ++match.games.issued;
        const auto result = games.outcome(*id, now);
        if (result.status == protocol::GameStatus::playing) {
            playing.push_back(*id);
            ++match.games.playing;
            return;
        }

        ++match.games.finished;
        ++side.games;
        side.won += result.status == protocol::GameStatus::won;
        side.lost_on_time += result.status == protocol::GameStatus::lost_on_time;
        side.stones += result.stones;
        side.avg_stones = static_cast<double>(side.stones) / side.games;
    };

    for (const auto& pair : match.pairs) {
        record(pair.as_first, match.first);
        record(pair.as_second, match.second);
    }
    return playing;
}

} // namespace

protocol::Match match_state(const std::string& id, const MatchSession& session) {
    protocol::Match match{};
    match.id = id;
    match.level = 14;
    match.pairs = MatchSession::pair_count;
    match.status = session.status;
    match.games = session.games;
    match.first = session.first;
    match.second = session.second;
    match.stones = match.first.stones + match.second.stones;
    match.created_at = timestamp(session.created_at);
    match.closes_at = timestamp(session.closes_at);
    if (session.finished_at) match.finished_at = timestamp(*session.finished_at);
    return match;
}

NextGameResult issue_next_game(const std::string& id, MatchSession& match, GameSessionStore& games,
                               const std::string& opponent, MoveTiming timing) {
    if (match.status == protocol::MatchStatus::finished) {
        return protocol::Next{std::nullopt, match_state(id, match)};
    }
    auto playing = refresh_progress(match, games);
    if (match.games.finished == match.games.total) {
        match.status = protocol::MatchStatus::finished;
        match.finished_at = MatchSession::Clock::now();
        return protocol::Next{std::nullopt, match_state(id, match)};
    }

    auto scheduled = next_match_game(match, [&](const std::string& game_id) {
        return std::find(playing.begin(), playing.end(), game_id) == playing.end();
    });
    if (!scheduled) return WaitForGames{std::move(playing)};

    auto game = start_match_game(*scheduled, opponent, timing);
    game.match = protocol::MatchReference{id, scheduled->pair};
    auto& pair = match.pairs[scheduled->pair];
    auto& slot = scheduled->client_side == Side::first ? pair.as_first : pair.as_second;
    protocol::Next next{game_state("", game, false), match_state(id, match)};
    auto game_id = games.create_match_game(std::move(game));
    if (!game_id) {
        return ActiveGameLimitReached{};
    }
    slot = std::move(game_id);
    next.game->id = *slot;
    ++match.games.issued;
    ++match.games.playing;
    next.match.games = match.games;
    return next;
}

} // namespace pretahovana::mock_server
