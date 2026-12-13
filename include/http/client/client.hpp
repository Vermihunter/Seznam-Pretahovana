#pragma once

#include <http/client/transport.hpp>
#include <protocol/listings.hpp>
#include <protocol/match.hpp>
#include <protocol/training.hpp>

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>

namespace pretahovana::http {

// Validate an HTTP(S) origin and remove an optional trailing slash.
void validate_origin(std::string& url);

struct ClientConfig {
    std::string base_url;
    std::string token{};
    std::string user_agent = "pretahovana-client/1";
    Timeouts timeouts{};
    std::chrono::milliseconds submit_reserve{2000};
    int concurrency{1};
    std::filesystem::path log_directory{"logs"};
    std::string log_commit{};
    std::string log_player{};
    std::filesystem::path ca_bundle{}; // Empty selects the system trust store.
};

ClientConfig client_config();

enum class Access { public_route, authenticated };

// One client per worker. Paths start at the configured origin, for example "/me".
class Client {
public:
    explicit Client(ClientConfig config = client_config());
    std::chrono::milliseconds submit_reserve() const {
        return config_.submit_reserve;
    }
    const std::filesystem::path& log_directory() const {
        return config_.log_directory;
    }
    const std::string& log_commit() const {
        return config_.log_commit;
    }
    const std::string& log_player() const {
        return config_.log_player;
    }

    // Read account usage and the published rules. Only rules are public.
    protocol::Account me();
    protocol::Rules rules();

    // Start a training game or retrieve a game with its full history.
    protocol::Game create_game(protocol::CreateGameRequest request);
    protocol::Game game(const std::string& id);
    // Play a hole at the supplied ply and return the resulting position.
    protocol::Game submit_move(const std::string& id, int hole, int ply);

    // List account games (one cursor page) or all competition matches.
    protocol::GamePage games(int limit = 100, std::optional<std::string> before = {},
                             std::optional<int> level = {}, std::optional<std::string> status = {});
    protocol::MatchList matches();

    // Start a competition match and retrieve its detailed score and issued games.
    protocol::Match create_match();
    protocol::Match match(const std::string& id);

    // Request the next game. A completed match returns an empty game.
    protocol::Next next_game(const std::string& match_id);

    Response get(const std::string& path, Access access);
    Response post(const std::string& path, Access access,
                  const std::optional<std::string>& json = std::nullopt,
                  RequestControl control = {});

private:
    static std::string resource_path(const char* collection, const std::string& id);
    Response request(const std::string& path, Access access, bool post, const std::string* json,
                     RequestControl control = {});
    ClientConfig config_;
    Transport transport_;
};

} // namespace pretahovana::http
