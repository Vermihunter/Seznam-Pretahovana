#pragma once

#include <http/transport.hpp>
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

    Response get(const std::string& path, Access access);
    Response post(const std::string& path, Access access, const std::optional<std::string>& json = std::nullopt);

private:
    Response request(const std::string& path, Access access, bool post, const std::string* json);
    ClientConfig config_;
    Transport transport_;
};

} // namespace pretahovana::http
