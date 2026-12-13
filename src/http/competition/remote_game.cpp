#include <tournament/reporting/mcts_statistics_json.hpp>
#include <http/competition/game_log.hpp>
#include <http/competition/remote_game.hpp>
#include <http/client/client.hpp>
#include <http/competition/move_recovery.hpp>
#include <http/competition/search_budget.hpp>
#include <protocol/position.hpp>

#include <algorithm>
#include <stdexcept>

namespace pretahovana::http {

protocol::Game run_remote_game(Client& client, IPlayer<>& player, protocol::Game game, SubmissionTiming* timing) {
    using namespace std::chrono;
    player.reset();
    GameLog log(client.log_directory(), game.id);
    nlohmann::json start{{"ply", game.ply}, {"level", game.level}, {"you_are", game.you_are}};
    if (!client.log_commit().empty()) start["git_commit"] = client.log_commit();
    if (!client.log_player().empty()) start["player"] = client.log_player();
    log.write("game_started", std::move(start));
    for (;;) {
        const auto position = protocol::to_position(game);
        if (!position.to_move) {
            log.write("game_finished", {{"ply", game.ply}, {"status", game.status}, {"stones", game.stones}});
            return game;
        }

        const auto limits = search_limits(game, client.submit_reserve());
        Move move{static_cast<std::uint8_t>(game.legal_moves.front())};
        SearchResult choice{};
        bool fallback = true;
        if (std::chrono::steady_clock::now() < limits.deadline) {
            choice = player.choose_move(position.board, *position.to_move, limits);
            if (choice.move && std::ranges::find(game.legal_moves, choice.move->hole) != game.legal_moves.end()) {
                move = *choice.move;
                fallback = false;
            } else if (std::chrono::steady_clock::now() < limits.deadline) {
                throw std::logic_error("Player must choose a legal move on its turn");
            }
        }

        nlohmann::json fields{{"ply", game.ply}, {"hole", move.hole}, {"fallback", fallback},
                              {"nodes_visited", choice.nodes_visited}, {"cutoffs", choice.cutoffs},
                              {"completed_depth", choice.completed_depth},
                              {"search_us", duration_cast<microseconds>(choice.elapsed).count()}};
        if (choice.mcts) fields["mcts"] = *choice.mcts;
        if (choice.forced_win.has_value()) fields["forced_win"] = *choice.forced_win;
        log.write("move_chosen", std::move(fields));
        const auto started = steady_clock::now();
        auto next = submit_turn(client, game, move, &log);
        const auto latency = duration_cast<microseconds>(steady_clock::now() - started);
        if (timing) {
            ++timing->count;
            timing->total += latency;
        }
        if (next.id != game.id || next.you_are != game.you_are) {
            throw std::invalid_argument("Move response belongs to a different game or side");
        }
        if (next.status == protocol::GameStatus::playing && next.ply <= game.ply) {
            throw std::invalid_argument("Move response did not advance the game");
        }
        log.write("turn_resolved", {{"ply", game.ply}, {"hole", move.hole}, {"latency_us", latency.count()},
                                    {"result_ply", next.ply}, {"status", next.status}});
        game = std::move(next);
    }
}

} // namespace pretahovana::http
