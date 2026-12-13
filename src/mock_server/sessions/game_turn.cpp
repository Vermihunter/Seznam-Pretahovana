#include <core/game/opening.hpp>
#include <mock_server/sessions/game_turn.hpp>
#include <mock_server/sessions/match_schedule.hpp>
#include <players/classical/greedy_player.hpp>
#include <players/classical/random_player.hpp>

namespace pretahovana::mock_server {
namespace {
std::vector<int> holes(Bitboard mask) {
    std::vector<int> result;
    while (mask) {
        result.push_back(std::countr_zero(mask));
        mask &= mask - 1;
    }
    return result;
}

void play(GameSession& game, Side mover, Move move, protocol::MoveAuthor author) {
    const auto stone = mover == game.you_are ? protocol::Stone::x : protocol::Stone::o;
    game.history.push_back({author, stone, move.hole, holes(game.board.captures(mover, move)), {}});
    game.board.play_unchecked(mover, move);
}

void play_opponent(GameSession& game, Side mover, const std::string& opponent) {
    const auto choice =
        opponent == "greedy"
            ? GreedyPlayer<>{}.choose_move(game.board, mover, {})
            : RandomPlayer<>(std::random_device{}()).choose_move(game.board, mover, {});
    play(game, mover, choice.move.value(), protocol::MoveAuthor::owl);
}

GameSession start_from_opening(int level, Side client_side, std::uint32_t seed,
                               const std::string& opponent, MoveTiming timing, const Now& now) {
    GameSession game;
    game.started_at = now();
    game.timing = timing;
    game.level = level;
    game.you_are = client_side;
    Side mover = Side::first;
    for (auto move : generate_opening(seed).moves) {
        play(game, mover, move, protocol::MoveAuthor::opening);
        mover = mover == Side::first ? Side::second : Side::first;
    }
    if (client_side == Side::second)
        play_opponent(game, mover, opponent);
    game.deadline = now() + game.timing.limit;
    return game;
}

} // namespace

GameSession start_game(protocol::CreateGameRequest request, const std::string& opponent,
                       MoveTiming timing, const Now& now) {
    std::mt19937 rng(std::random_device{}());
    const bool second =
        request.side == protocol::RequestedSide::second ||
        (request.side == protocol::RequestedSide::random && std::bernoulli_distribution{}(rng));
    const Side side = second ? Side::second : Side::first;
    return start_from_opening(request.level, side, rng(), opponent, timing, now);
}

GameSession start_match_game(const ScheduledMatchGame& scheduled, const std::string& opponent,
                             MoveTiming timing, const Now& now) {
    return start_from_opening(14, scheduled.client_side, scheduled.opening_seed, opponent, timing,
                              now);
}

void expire_turn(GameSession& game, TurnClock::time_point now) {
    if (game.status != protocol::GameStatus::playing || !game.deadline)
        return;
    const auto expires = *game.deadline + game.timing.grace;
    if (now <= expires)
        return;
    game.status = protocol::GameStatus::lost_on_time;
    game.finished_at = game.created_at + (expires - game.started_at);
    game.deadline.reset();
}

TurnResult submit_turn(GameSession& game, protocol::MoveRequest request,
                       const std::string& opponent, std::chrono::steady_clock::time_point received,
                       const Now& now) {
    expire_turn(game, received);
    if (game.status != protocol::GameStatus::playing)
        return TurnResult::finished;
    if (request.ply != game.ply())
        return TurnResult::stale;
    if (request.hole < 0 || request.hole >= board_size ||
        !(game.board.legal_moves() & (Bitboard{1} << request.hole)))
        return TurnResult::illegal;

    play(game, game.you_are, Move{static_cast<std::uint8_t>(request.hole)},
         protocol::MoveAuthor::you);
    if (game.deadline) {
        const auto elapsed = received - (*game.deadline - game.timing.limit);
        game.history.back().ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::max(elapsed, decltype(received)::duration::zero()))
                                     .count();
    }
    if (!game.board.is_terminal()) {
        const Side owl = game.you_are == Side::first ? Side::second : Side::first;
        play_opponent(game, owl, opponent);
    }
    if (game.board.is_terminal()) {
        game.status = game.board.score(game.you_are) > 0 ? protocol::GameStatus::won
                                                         : protocol::GameStatus::lost;
        game.deadline.reset();
    } else {
        game.deadline = now() + game.timing.limit;
    }
    return TurnResult::accepted;
}

} // namespace pretahovana::mock_server
