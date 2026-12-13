#include <mock_server/server_config.hpp>

#include <dotenv.h>

#include <charconv>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace pretahovana::mock_server {

namespace {

std::optional<std::string_view> setting_value(const char* key,
                                              std::optional<std::string_view> override_value) {
    if (override_value)
        return override_value;
    if (const char* value = std::getenv(key))
        return value;
    return std::nullopt;
}

unsigned parse_budget(std::string_view value, std::string_view setting) {
    unsigned budget{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, budget);
    if (error != std::errc{} || pos != end) {
        throw std::invalid_argument("Expected a nonnegative integer for " + std::string(setting));
    }
    return budget;
}

std::chrono::milliseconds parse_milliseconds(std::string_view value, std::string_view setting) {
    int ms{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, ms);
    if (error != std::errc{} || pos != end || ms < 0)
        throw std::invalid_argument("Expected nonnegative milliseconds for " +
                                    std::string(setting));
    return std::chrono::milliseconds(ms);
}

std::vector<MoveFault> parse_move_faults(std::string_view text) {
    std::vector<MoveFault> steps;
    if (text.empty())
        return steps;
    while (true) {
        const auto comma = text.find(',');
        const auto step = text.substr(0, comma);
        if (step == "pass")
            steps.push_back(MoveFault::pass);
        else if (step == "unavailable")
            steps.push_back(MoveFault::unavailable);
        else if (step == "malformed")
            steps.push_back(MoveFault::malformed);
        else if (step == "drop")
            steps.push_back(MoveFault::drop);
        else
            throw std::invalid_argument("Invalid step in MOCK_MOVE_FAULTS: " + std::string(step));
        if (comma == text.npos)
            return steps;
        text.remove_prefix(comma + 1);
    }
}

} // namespace

void load_server_config(Options& options, const std::string& env_file,
                        const ServerOverrides& overrides) {
    dotenv::env.load_dotenv(env_file, false, false);
    if (auto limit = setting_value("MOCK_MOVE_LIMIT_MS", overrides.move_limit)) {
        options.timing.limit = parse_milliseconds(*limit, "MOCK_MOVE_LIMIT_MS");
    }
    if (auto grace = setting_value("MOCK_MOVE_GRACE_MS", overrides.move_grace)) {
        options.timing.grace = parse_milliseconds(*grace, "MOCK_MOVE_GRACE_MS");
    }
    if (auto budget = setting_value("MOCK_MAX_GAMES", overrides.max_games)) {
        options.max_games = parse_budget(*budget, "MOCK_MAX_GAMES");
    }
    if (const char* faults = std::getenv("MOCK_MOVE_FAULTS")) {
        options.move_faults = parse_move_faults(faults);
    }
    auto& delay = options.network_delay;
    auto read_delay = [](const char* key) {
        const char* value = std::getenv(key);
        return value ? parse_milliseconds(value, key) : std::chrono::milliseconds::zero();
    };
    delay.request = read_delay("MOCK_REQUEST_DELAY_MS");
    delay.response = read_delay("MOCK_RESPONSE_DELAY_MS");
    delay.jitter = read_delay("MOCK_DELAY_JITTER_MS");
    delay.spike = read_delay("MOCK_DELAY_SPIKE_MS");
    if (const char* percent = std::getenv("MOCK_DELAY_SPIKE_PERCENT")) {
        delay.spike_percent = parse_budget(percent, "MOCK_DELAY_SPIKE_PERCENT");
        if (delay.spike_percent > 100) {
            throw std::invalid_argument("MOCK_DELAY_SPIKE_PERCENT must be between 0 and 100");
        }
    }
    if (const char* seed = std::getenv("MOCK_DELAY_SEED")) {
        delay.seed = parse_budget(seed, "MOCK_DELAY_SEED");
    }
    if (const char* window = std::getenv("MOCK_MATCH_WINDOW_MS")) {
        options.match_window = parse_milliseconds(window, "MOCK_MATCH_WINDOW_MS");
    }
    if (const char* budget = std::getenv("MOCK_MAX_MATCHES")) {
        options.max_matches = parse_budget(budget, "MOCK_MAX_MATCHES");
    }
}
} // namespace pretahovana::mock_server
