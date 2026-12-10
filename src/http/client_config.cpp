#include <http/client.hpp>

#include <dotenv.h>
#include <charconv>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::http {
namespace {

std::chrono::milliseconds read_timeout(const char* key, std::chrono::milliseconds fallback) {
    const char* text = std::getenv(key);
    if (!text) return fallback;

    std::string_view value(text);
    const auto end = value.data() + value.size();
    long ms{};
    const auto [pos, error] = std::from_chars(value.data(), end, ms);
    if (error != std::errc{} || pos != end || ms <= 0) {
        throw std::invalid_argument(std::string(key) + " must be a positive number of milliseconds");
    }
    return std::chrono::milliseconds(ms);
}

Timeouts load_timeouts() {
    dotenv::env.load_dotenv(".env.client.local", false, false);
    Timeouts defaults;
    return {read_timeout("CLIENT_CONNECT_TIMEOUT_MS", defaults.connect),
            read_timeout("CLIENT_REQUEST_TIMEOUT_MS", defaults.total)};
}

} // namespace

Timeouts client_timeouts() {
    static const Timeouts settings = load_timeouts();
    return settings;
}

ClientConfig client_config() {
    ClientConfig config;
    config.timeouts = client_timeouts(); // Loads the client environment once.
    if (const char* url = std::getenv("CLIENT_BASE_URL")) config.base_url = url;
    if (const char* token = std::getenv("CLIENT_TOKEN")) config.token = token;
    if (const char* agent = std::getenv("CLIENT_USER_AGENT")) config.user_agent = agent;
    return config;
}

} // namespace pretahovana::http
