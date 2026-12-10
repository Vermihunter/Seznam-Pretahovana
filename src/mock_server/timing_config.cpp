#include <mock_server/timing_config.hpp>

#include <charconv>
#include <cstdlib>
#include <dotenv.h>
#include <stdexcept>
#include <string>

namespace pretahovana::mock_server {

std::chrono::milliseconds parse_milliseconds(std::string_view value, std::string_view setting) {
    int ms{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, ms);
    if (error != std::errc{} || pos != end || ms < 0)
        throw std::invalid_argument("Expected nonnegative milliseconds for " + std::string(setting));
    return std::chrono::milliseconds(ms);
}

MoveTiming load_move_timing(const std::string& env_file,
                          std::optional<std::chrono::milliseconds> limit,
                          std::optional<std::chrono::milliseconds> grace) {
    MoveTiming timing;
    dotenv::env.load_dotenv(env_file, false, false);
    if (limit) timing.limit = *limit;
    else if (const char* value = std::getenv("MOCK_MOVE_LIMIT_MS"))
        timing.limit = parse_milliseconds(value, "MOCK_MOVE_LIMIT_MS");
    if (grace) timing.grace = *grace;
    else if (const char* value = std::getenv("MOCK_MOVE_GRACE_MS"))
        timing.grace = parse_milliseconds(value, "MOCK_MOVE_GRACE_MS");
    return timing;
}
} // namespace pretahovana::mock_server
