#include <http/remote_game.hpp>
#include <http/client.hpp>
#include <http/move_recovery.hpp>
#include <http/search_budget.hpp>
#include <protocol/position.hpp>

#include <algorithm>
#include <stdexcept>

namespace pretahovana::http {

protocol::Game run_remote_game(Client& client, IPlayer<>& player, protocol::Game game) {
    for (;;) {
        const auto position = protocol::to_position(game);
        if (!position.to_move) return game;

        const auto limits = search_limits(game, client.submit_reserve());
        Move move{static_cast<std::uint8_t>(game.legal_moves.front())};
        if (std::chrono::steady_clock::now() < limits.deadline) {
            const auto choice = player.choose_move(position.board, *position.to_move, limits);
            if (choice.move && std::ranges::find(game.legal_moves, choice.move->hole) != game.legal_moves.end()) {
                move = *choice.move;
            } else if (std::chrono::steady_clock::now() < limits.deadline) {
                throw std::logic_error("Player must choose a legal move on its turn");
            }
        }

        auto next = submit_turn(client, game, move);
        if (next.id != game.id || next.you_are != game.you_are) {
            throw std::invalid_argument("Move response belongs to a different game or side");
        }
        if (next.status == protocol::GameStatus::playing && next.ply <= game.ply) {
            throw std::invalid_argument("Move response did not advance the game");
        }
        game = std::move(next);
    }
}

} // namespace pretahovana::http
