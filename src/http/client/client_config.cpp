#include <http/client/client.hpp>

#include <dotenv.h>

#include <charconv>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::http {
namespace {

int read_concurrency(int fallback) {
    const char* text = std::getenv("CLIENT_CONCURRENCY");
    if (!text)
        return fallback;
    const std::string_view value(text);
    int count{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, count);
    if (pos != end || error != std::errc{} || count < 1 || count > 20) {
        throw std::invalid_argument("CLIENT_CONCURRENCY must be between 1 and 20");
    }
    return count;
}

std::chrono::milliseconds read_duration(const char* key, std::chrono::milliseconds fallback,
                                        long minimum = 1) {
    const char* text = std::getenv(key);
    if (!text)
        return fallback;

    std::string_view value(text);
    const auto end = value.data() + value.size();
    long ms{};
    const auto [pos, error] = std::from_chars(value.data(), end, ms);
    if (error != std::errc{} || pos != end || ms < minimum) {
        throw std::invalid_argument(std::string(key) + " must be at least " +
                                    std::to_string(minimum) + " ms");
    }
    return std::chrono::milliseconds(ms);
}

Timeouts load_timeouts() {
    dotenv::env.load_dotenv(".env.client.local", false, false);
    Timeouts defaults;
    return {read_duration("CLIENT_CONNECT_TIMEOUT_MS", defaults.connect),
            read_duration("CLIENT_REQUEST_TIMEOUT_MS", defaults.total)};
}

} // namespace

Timeouts client_timeouts() {
    static const Timeouts settings = load_timeouts();
    return settings;
}

ClientConfig client_config() {
    ClientConfig config;
    config.timeouts = client_timeouts(); // Loads the client environment once.
    config.concurrency = read_concurrency(config.concurrency);
    config.submit_reserve = read_duration("CLIENT_SUBMIT_RESERVE_MS", config.submit_reserve, 0);
    if (const char* url = std::getenv("CLIENT_BASE_URL"))
        config.base_url = url;
    if (const char* token = std::getenv("CLIENT_TOKEN"))
        config.token = token;
    if (const char* directory = std::getenv("CLIENT_LOG_DIR"))
        config.log_directory = directory;
    if (const char* agent = std::getenv("CLIENT_USER_AGENT"))
        config.user_agent = agent;
    return config;
}

} // namespace pretahovana::http
