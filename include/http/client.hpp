#pragma once

#include <http/transport.hpp>
#include <protocol/training.hpp>
#include <optional>

namespace pretahovana::http {

struct ClientConfig {
    std::string base_url;
    std::string token;
    std::string user_agent = "pretahovana-client/1";
    Timeouts timeouts;
};

ClientConfig client_config();

enum class Access { public_route, authenticated };

// One client per worker. Paths start at the configured origin, for example "/me".
class Client {
public:
    explicit Client(ClientConfig config = client_config());

    // Read account usage and the published rules. Only rules are public.
    protocol::Account me();
    protocol::Rules rules();

    // Start a training game or retrieve a game with its full history.
    protocol::Game create_game(protocol::CreateGameRequest request);
    protocol::Game game(const std::string& id);
    // Play a hole at the supplied ply and return the resulting position.
    protocol::Game submit_move(const std::string& id, int hole, int ply);

    Response get(const std::string& path, Access access);
    Response post(const std::string& path, Access access, const std::optional<std::string>& json = std::nullopt);

private:
    Response request(const std::string& path, Access access, bool post, const std::string* json);
    ClientConfig config_;
    Transport transport_;
};

} // namespace pretahovana::http
