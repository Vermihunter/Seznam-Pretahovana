#pragma once

#include <protocol/move.hpp>
#include <protocol/receipt_time.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pretahovana::protocol {

// Enumerators use the exact REST string values.
enum class Side { first, second };
enum class RequestedSide { first, second, random };
enum class GameStatus { playing, won, lost, lost_on_time };
enum class ToMove { you };

// Starts a training game at the requested level and side.
struct CreateGameRequest {
    int level; // Training levels 1 through 13.
    RequestedSide side = RequestedSide::random;
};

// Counts the stones each player currently owns.
struct Stones {
    int you;
    int owl;
};

// Identifies the match and opening pair a game belongs to.
struct MatchReference {
    std::string id;
    int pair; // Zero-based opening pair index.
};

// Summarizes the client's move times in milliseconds.
struct ThinkMs {
    std::int64_t total;
    int max;
};

// Reports a game position and recent moves from the client's perspective.
struct Game {
    std::string id;
    int level;
    Side you_are;

    GameStatus status;
    int ply;                       // Number of moves already played, including the opening.
    std::optional<ToMove> to_move; // JSON null when finished.

    std::string board; // In hole order, x is yours, o is the owl's, and . is empty.
    std::vector<std::string> picture;
    Stones stones;

    std::vector<int> legal_moves;
    std::vector<Move> last_moves;

    std::optional<int> move_limit_ms;    // Required while playing, may be omitted when finished.
    std::optional<std::string> deadline; // Omitted when finished.

    std::optional<MatchReference> match; // Omitted for training games.

    // GET /games/{id} adds full history and timing details.
    std::optional<std::vector<Move>> moves;
    std::optional<ThinkMs> think_ms;
    std::optional<std::string> created_at;
    std::optional<std::string> finished_at; // Omitted while playing.
    std::optional<ReceiptTime> received_at; // Local metadata, omitted from JSON.
};

} // namespace pretahovana::protocol
