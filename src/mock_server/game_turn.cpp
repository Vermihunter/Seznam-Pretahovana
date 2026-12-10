#include <mock_server/game_turn.hpp>
#include <core/greedy_player.hpp>
#include <core/opening.hpp>

namespace pretahovana::mock_server {
namespace {
constexpr auto move_budget = std::chrono::seconds(5);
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
    const auto choice = opponent == "greedy" ? GreedyPlayer<>{}.choose_move(game.board, mover, {})
        : RandomPlayer<>(std::random_device{}()).choose_move(game.board, mover, {});
    play(game, mover, choice.move.value(), protocol::MoveAuthor::owl);
}
} // namespace

GameSession start_game(protocol::CreateGameRequest request, const std::string& opponent) {
    std::mt19937 rng(std::random_device{}());
    GameSession game;
    game.level = request.level;
    const bool second = request.side == protocol::RequestedSide::second ||
        (request.side == protocol::RequestedSide::random && std::bernoulli_distribution{}(rng));
    game.you_are = second ? Side::second : Side::first;
    Side mover = Side::first;
    for (auto move : generate_opening(rng()).moves) {
        play(game, mover, move, protocol::MoveAuthor::opening);
        mover = mover == Side::first ? Side::second : Side::first;
    }
    if (second) play_opponent(game, mover, opponent);
    game.deadline = std::chrono::steady_clock::now() + move_budget;
    return game;
}

TurnResult submit_turn(GameSession& game, protocol::MoveRequest request, const std::string& opponent,
                       std::chrono::steady_clock::time_point received) {
    if (game.status != protocol::GameStatus::playing) return TurnResult::finished;
    if (request.ply != game.ply()) return TurnResult::stale;
    if (request.hole < 0 || request.hole >= board_size ||
        !(game.board.legal_moves() & (Bitboard{1} << request.hole))) return TurnResult::illegal;

    play(game, game.you_are, Move{static_cast<std::uint8_t>(request.hole)}, protocol::MoveAuthor::you);
    if (game.deadline) {
        const auto elapsed = received - (*game.deadline - move_budget);
        game.history.back().ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::max(elapsed, decltype(received)::duration::zero())).count();
    }
    if (!game.board.is_terminal()) {
        const Side owl = game.you_are == Side::first ? Side::second : Side::first;
        play_opponent(game, owl, opponent);
    }
    if (game.board.is_terminal()) {
        game.status = game.board.score(game.you_are) > 0 ? protocol::GameStatus::won : protocol::GameStatus::lost;
        game.deadline.reset();
    } else {
        game.deadline = std::chrono::steady_clock::now() + move_budget;
    }
    return TurnResult::accepted;
}

} // namespace pretahovana::mock_server
