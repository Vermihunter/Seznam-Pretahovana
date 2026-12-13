#include <config/mcts_config.hpp>

#include <nlohmann/json.hpp>

#include <fstream>
#include <limits>
#include <stdexcept>

namespace pretahovana {
namespace {

RolloutStrategy read_rollout(const nlohmann::json& value) {
    if (value == "uniform_random")
        return RolloutStrategy::uniform_random;
    if (value == "capture_gain")
        return RolloutStrategy::capture_gain;
    throw std::invalid_argument("Unknown MCTS rollout strategy");
}

// JSON permits implicit narrowing. Check the range before converting budget and seed.
template <class Integer>
Integer read_unsigned(const nlohmann::json& config, const char* key) {
    const auto& value = config.at(key);
    if (!value.is_number_unsigned() ||
        value.get<std::uint64_t>() > std::numeric_limits<Integer>::max()) {
        throw std::invalid_argument(std::string(key) + " must be a nonnegative integer in range");
    }
    return value.get<Integer>();
}

} // namespace

std::filesystem::path default_mcts_config_path() {
    return MCTS_DEFAULT_CONFIG_FILE;
}

MctsOptions load_mcts_options() {
    return load_mcts_options(default_mcts_config_path());
}

MctsOptions load_mcts_options(const std::filesystem::path& config_file) {
    std::ifstream input(config_file);
    if (!input)
        throw std::runtime_error("Could not open MCTS config: " + config_file.string());

    try {
        const auto config = nlohmann::json::parse(input);
        const auto& exploration = config.at("uct_exploration");
        if (!exploration.is_number())
            throw std::invalid_argument("uct_exploration must be a number");

        MctsOptions options{
            .uct_exploration = exploration.get<double>(),
            .simulation_limit = read_unsigned<std::int64_t>(config, "simulation_limit"),
            .seed = read_unsigned<std::uint32_t>(config, "seed"),
            .rollout = read_rollout(config.at("rollout")),
        };
        if (config.contains("endgame_empties")) {
            options.endgame_empties = read_unsigned<int>(config, "endgame_empties");
        }
        options.validate();
        return options;
    } catch (const nlohmann::json::exception& error) {
        throw std::invalid_argument(config_file.string() + ": " + error.what());
    }
}

} // namespace pretahovana
