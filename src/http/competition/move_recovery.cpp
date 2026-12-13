#include <http/client/client.hpp>
#include <http/competition/game_log.hpp>
#include <http/competition/move_recovery.hpp>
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

// Prefer the server snapshot attached to a conflict; fetch one for an ambiguous gateway failure.
protocol::Game reconcile_http_error(Client& client, const std::string& id, const HttpError& error) {
    if (error.status == 409 && error.details) {
        const auto& details = *error.details;
        if (details.error == "wrong_ply") {
            return details.game ? *details.game : client.game(id);
        }
        if (details.error == "game_over" || details.error == "lost_on_time") {
            auto final = details.game ? *details.game : client.game(id);
            if (final.status != protocol::GameStatus::playing) {
                return final;
            }
        }
    }
    if (ambiguous_status(error.status)) {
        return client.game(id);
    }

    throw error;
}

// A later ply or terminal snapshot settles the submission for this game and seat.
bool turn_resolved(const protocol::Game& game, const protocol::Game& current) {
    if (current.id != game.id || current.you_are != game.you_are || current.ply < game.ply) {
        throw std::invalid_argument("Recovery returned a different game, side or earlier ply");
    }

    const auto position = protocol::to_position(current);
    return !position.to_move || current.ply > game.ply;
}

// Permit one retry on the same board, within both the original and recovered deadlines.
bool can_retry(const protocol::Game& game, const protocol::Game& current, Move move, int attempt) {
    using namespace std::chrono;
    const auto deadline =
        std::min(search_limits(game, 0ms).deadline, search_limits(current, 0ms).deadline);
    if (attempt != 0 || current.board != game.board || steady_clock::now() >= deadline) {
        return false;
    }

    return std::ranges::find(current.legal_moves, move.hole) != current.legal_moves.end();
}

} // namespace

// Submit once, reconcile an uncertain outcome, and retry only a confirmed outstanding turn.
protocol::Game submit_turn(Client& client, const protocol::Game& game, Move move, GameLog* log) {
    using namespace std::chrono;
    for (int attempt = 0;; ++attempt) {
        protocol::Game current;
        std::exception_ptr failure;
        const auto started = steady_clock::now();

        // Record this attempt before fetching the server state.
        auto log_failure = [&](const char* reason, long status = 0) {
            if (!log) {
                return;
            }

            const auto latency = duration_cast<microseconds>(steady_clock::now() - started);
            nlohmann::json fields{{"reason", reason},
                                  {"ply", game.ply},
                                  {"hole", move.hole},
                                  {"attempt", attempt + 1},
                                  {"latency_us", latency.count()}};
            if (status) {
                fields["http_status"] = status;
            }

            log->write("submission_failed", std::move(fields));
        };

        // A lost or undecodable response needs a fresh snapshot, never a blind second POST.
        auto recover_response = [&](const char* reason) {
            log_failure(reason);
            failure = std::current_exception();
            return client.game(game.id);
        };

        try {
            return client.submit_move(game.id, move.hole, game.ply);
        } catch (const HttpError& error) {
            failure = std::current_exception();
            log_failure(error.status == 408 || error.status == 504 ? "http_timeout" : "http_error",
                        error.status);
            current = reconcile_http_error(client, game.id, error);
        } catch (const RequestTimeout&) {
            current = recover_response("request_timeout");
        } catch (const TransportError&) {
            current = recover_response("transport_error");
        } catch (const ProtocolError&) {
            current = recover_response("protocol_error");
        }

        if (turn_resolved(game, current)) {
            return current;
        }

        // Preserve the submission error when the server cannot confirm a safe retry.
        if (!can_retry(game, current, move, attempt)) {
            std::rethrow_exception(failure);
        }
    }
}

} // namespace pretahovana::http
