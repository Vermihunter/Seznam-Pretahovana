#include <http/competition/game_log.hpp>
#include <http/competition/move_recovery.hpp>
#include <http/client/client.hpp>
#include <http/competition/search_budget.hpp>
#include <protocol/position.hpp>

#include <algorithm>
#include <exception>

namespace pretahovana::http {
namespace {

// A gateway can fail before or after forwarding the move.
bool ambiguous_status(long status) {
    return status == 408 || status == 500 || status == 502 || status == 503 || status == 504;
}

protocol::Game reconcile_http_error(Client& client, const std::string& id, const HttpError& error) {
    if (error.status == 409 && error.details) {
        const auto& details = *error.details;
        if (details.error == "wrong_ply") {
            return details.game ? *details.game : client.game(id);
        }
        if (details.error == "game_over" || details.error == "lost_on_time") {
            auto final = details.game ? *details.game : client.game(id);
            if (final.status != protocol::GameStatus::playing) return final;
        }
    }
    if (ambiguous_status(error.status)) return client.game(id);
    throw error;
}

} // namespace

protocol::Game submit_turn(Client& client, const protocol::Game& game, Move move, GameLog* log) {
    using namespace std::chrono;
    for (int attempt = 0; ; ++attempt) {
        protocol::Game current;
        std::exception_ptr failure;
        const auto started = steady_clock::now();
        auto log_failure = [&](const char* reason, long status = 0) {
            if (!log) return;
            const auto latency = duration_cast<microseconds>(steady_clock::now() - started);
            nlohmann::json fields{{"reason", reason}, {"ply", game.ply}, {"hole", move.hole},
                                  {"attempt", attempt + 1}, {"latency_us", latency.count()}};
            if (status) fields["http_status"] = status;
            log->write("submission_failed", std::move(fields));
        };
        try {
            return client.submit_move(game.id, move.hole, game.ply);
        } catch (const HttpError& error) {
            failure = std::current_exception();
            log_failure(error.status == 408 || error.status == 504 ? "http_timeout" : "http_error", error.status);
            current = reconcile_http_error(client, game.id, error);
        } catch (const RequestTimeout&) {
            log_failure("request_timeout");
            failure = std::current_exception();
            current = client.game(game.id);
        } catch (const TransportError&) {
            log_failure("transport_error");
            failure = std::current_exception();
            current = client.game(game.id);
        } catch (const ProtocolError&) {
            log_failure("protocol_error");
            failure = std::current_exception();
            current = client.game(game.id);
        }

        if (current.id != game.id || current.you_are != game.you_are || current.ply < game.ply) {
            throw std::invalid_argument("Recovery returned a different game, side or earlier ply");
        }
        const auto position = protocol::to_position(current);
        if (!position.to_move || current.ply > game.ply) return current;

        // A fresh GET must never extend the original turn's deadline.
        const auto deadline = std::min(search_limits(game, 0ms).deadline, search_limits(current, 0ms).deadline);
        if (attempt != 0 || current.board != game.board || steady_clock::now() >= deadline ||
            std::ranges::find(current.legal_moves, move.hole) == current.legal_moves.end()) {
            std::rethrow_exception(failure);
        }
    }
}

} // namespace pretahovana::http
