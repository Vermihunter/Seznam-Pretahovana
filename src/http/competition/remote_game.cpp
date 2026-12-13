#include <http/client/client.hpp>
#include <http/competition/game_log.hpp>
#include <http/competition/move_recovery.hpp>
#include <http/competition/remote_game.hpp>
#include <http/competition/search_budget.hpp>
#include <protocol/position.hpp>
#include <tournament/reporting/mcts_statistics_json.hpp>

#include <algorithm>
#include <stdexcept>

namespace pretahovana::http {
namespace {

using namespace std::chrono;

// Keep the submitted hole together with the search statistics that explain its selection.
struct TurnChoice {
    Move move;
    SearchResult search;
    bool fallback;
};

// Use the server's first legal hole when the player runs out of time without a legal move.
TurnChoice choose_turn(IPlayer<>& player, const protocol::Game& game,
                       const protocol::Position& position, SearchLimits limits) {
    TurnChoice choice{Move{static_cast<std::uint8_t>(game.legal_moves.front())}, {}, true};
    if (steady_clock::now() >= limits.deadline) {
        return choice;
    }

    choice.search = player.choose_move(position.board, *position.to_move, limits);
    const auto candidate = choice.search.move;
    if (candidate &&
        std::ranges::find(game.legal_moves, candidate->hole) != game.legal_moves.end()) {
        choice.move = *candidate;
        choice.fallback = false;
        return choice;
    }

    // An invalid choice before the deadline is a player error.
    if (steady_clock::now() < limits.deadline) {
        throw std::logic_error("Player must choose a legal move on its turn");
    }

    return choice;
}

// Record the optional build and player identifiers once per game.
void log_start(GameLog& log, const Client& client, const protocol::Game& game) {
    nlohmann::json fields{{"ply", game.ply}, {"level", game.level}, {"you_are", game.you_are}};
    if (!client.log_commit().empty()) {
        fields["git_commit"] = client.log_commit();
    }
    if (!client.log_player().empty()) {
        fields["player"] = client.log_player();
    }

    log.write("game_started", std::move(fields));
}

// Keep search telemetry separate from submission latency, which includes recovery.
void log_choice(GameLog& log, int ply, const TurnChoice& choice) {
    const auto& search = choice.search;
    nlohmann::json fields{{"ply", ply},
                          {"hole", choice.move.hole},
                          {"fallback", choice.fallback},
                          {"nodes_visited", search.nodes_visited},
                          {"cutoffs", search.cutoffs},
                          {"completed_depth", search.completed_depth},
                          {"search_us", duration_cast<microseconds>(search.elapsed).count()}};

    // Emit strategy-specific fields only when the player supplied them.
    if (search.mcts) {
        fields["mcts"] = *search.mcts;
    }
    if (search.forced_win.has_value()) {
        fields["forced_win"] = *search.forced_win;
    }

    log.write("move_chosen", std::move(fields));
}

// Resolve a submission, account for its latency, and verify the returned session before advancing.
protocol::Game resolve_turn(Client& client, const protocol::Game& game, Move move, GameLog& log,
                            SubmissionTiming* timing) {
    const auto started = steady_clock::now();
    auto next = submit_turn(client, game, move, &log);
    const auto latency = duration_cast<microseconds>(steady_clock::now() - started);
    if (timing) {
        ++timing->count;
        timing->total += latency;
    }

    // A terminal response can finish the game at the same ply.
    if (next.id != game.id || next.you_are != game.you_are) {
        throw std::invalid_argument("Move response belongs to a different game or side");
    }
    if (next.status == protocol::GameStatus::playing && next.ply <= game.ply) {
        throw std::invalid_argument("Move response did not advance the game");
    }

    log.write("turn_resolved", {{"ply", game.ply},
                                {"hole", move.hole},
                                {"latency_us", latency.count()},
                                {"result_ply", next.ply},
                                {"status", next.status}});
    return next;
}

} // namespace

// Play successive server snapshots with one player session until a terminal snapshot arrives.
protocol::Game run_remote_game(Client& client, IPlayer<>& player, protocol::Game game,
                               SubmissionTiming* timing) {
    player.reset();
    GameLog log(client.log_directory(), game.id);
    log_start(log, client, game);

    for (;;) {
        const auto position = protocol::to_position(game);
        if (!position.to_move) {
            log.write("game_finished",
                      {{"ply", game.ply}, {"status", game.status}, {"stones", game.stones}});
            return game;
        }

        // Budget search from this snapshot before timing the submission separately.
        const auto limits = search_limits(game, client.submit_reserve());
        const auto choice = choose_turn(player, game, position, limits);
        log_choice(log, game.ply, choice);
        game = resolve_turn(client, game, choice.move, log, timing);
    }
}

} // namespace pretahovana::http
