#include <mock_server/game_state.hpp>
#include <core/board_render.hpp>

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace pretahovana::mock_server {
namespace {
std::string timestamp(std::chrono::system_clock::time_point time) {
    const auto seconds = std::chrono::floor<std::chrono::seconds>(time);
    const auto fraction = std::chrono::duration_cast<std::chrono::milliseconds>(time - seconds);
    const auto raw = std::chrono::system_clock::to_time_t(seconds);
    std::tm utc{};
    gmtime_r(&raw, &utc);
    std::ostringstream text;
    text << std::put_time(&utc, "%Y-%m-%dT%H:%M:%S") << '.' << std::setfill('0')
         << std::setw(3) << fraction.count() << 'Z';
    return text.str();
}
} // namespace

protocol::Game game_state(const std::string& id, const GameSession& session, bool include_details) {
    protocol::Game state{};
    state.id = id;
    state.level = session.level;
    const bool first = session.you_are == Side::first;
    state.you_are = first ? protocol::Side::first : protocol::Side::second;
    state.status = session.status;
    state.ply = session.ply();
    state.board = encode_board(session.board, session.you_are);
    std::istringstream picture(render_board(session.board, session.you_are));
    for (std::string row; std::getline(picture, row);) state.picture.push_back(row);
    state.stones = {session.board.stone_count(session.you_are),
                    session.board.stone_count(first ? Side::second : Side::first)};
    state.move_limit_ms = session.timing.limit.count();
    if (session.status == protocol::GameStatus::playing) {
        state.to_move = protocol::ToMove::you;
        for (auto mask = session.board.legal_moves(); mask; mask &= mask - 1)
            state.legal_moves.push_back(std::countr_zero(mask));
        if (session.deadline)
            state.deadline = timestamp(session.created_at + (*session.deadline - session.started_at));
    }
    auto last = std::find_if(session.history.rbegin(), session.history.rend(), [](const auto& move) {
        return move.by == protocol::MoveAuthor::you;
    });
    auto begin = last == session.history.rend() ? session.history.begin() : std::prev(last.base());
    state.last_moves.assign(begin, session.history.end());
    if (include_details) {
        state.moves = session.history;
        state.created_at = timestamp(session.created_at);
        if (session.finished_at) state.finished_at = timestamp(*session.finished_at);
        protocol::ThinkMs times{};
        for (const auto& move : session.history) {
            if (move.by == protocol::MoveAuthor::you && move.ms) {
                times.total += *move.ms;
                times.max = std::max(times.max, *move.ms);
            }
        }
        state.think_ms = times;
    }
    return state;
}
} // namespace pretahovana::mock_server
