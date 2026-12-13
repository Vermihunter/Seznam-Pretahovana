#include <cli/neural/nn-reinforce/settings.hpp>
#include <neural/inference/device.hpp>
#include <training/reinforcement/json_file.hpp>

#include <cmath>
#include <limits>

namespace pretahovana::cli {
namespace {
using Json = nlohmann::json;

void apply_overrides(Json& base, const Json& overrides) {
    if (!overrides.is_object())
        throw std::invalid_argument("Expected a JSON configuration object");
    for (const auto& [key, value] : overrides.items()) {
        if (!base.contains(key))
            throw std::invalid_argument("Unknown reinforcement setting: " + key);
        if (base.at(key).is_object())
            apply_overrides(base.at(key), value);
        else
            base[key] = value;
    }
}

unsigned count(const Json& group, const char* key, unsigned minimum = 1,
               unsigned maximum = UINT32_MAX) {
    const auto& value = group.at(key);
    if (!value.is_number_unsigned())
        throw std::invalid_argument(std::string("Expected a nonnegative integer for ") + key);
    const auto n = value.get<std::uint64_t>();
    if (n < minimum || n > maximum)
        throw std::invalid_argument(std::string("Out of range: ") + key);
    return static_cast<unsigned>(n);
}

double number(const Json& group, const char* key) {
    const auto& value = group.at(key);
    if (!value.is_number() || !std::isfinite(value.get<double>()))
        throw std::invalid_argument(std::string("Expected a finite number for ") + key);
    return value.get<double>();
}
} // namespace

Json load_reinforce_config(const std::filesystem::path& overrides) {
    auto config = training::read_json(REINFORCE_DEFAULTS);
    if (!overrides.empty())
        apply_overrides(config, training::read_json(overrides));
    return config;
}

ReinforceSettings parse_reinforce_config(const Json& config) {
    ReinforceSettings settings;
    auto& run = settings.training;
    run.seed = count(config, "seed", 0);
    run.device = neural::select_device(config.at("device").get<std::string>());

    const auto& play = config.at("self_play");
    run.games = count(play, "games");
    run.workers = count(play, "workers");
    run.self_play.search = {.uct_exploration = number(play, "exploration"),
                            .simulation_limit = count(play, "simulations"),
                            .seed = run.seed};
    run.self_play.node_limit = count(play, "node_limit", 2);
    run.self_play.temperature.initial = number(play, "temperature");
    if (!play.at("greedy_from_ply").is_null())
        run.self_play.temperature.greedy_from_ply = count(play, "greedy_from_ply", 0);
    run.noise = {.alpha = number(play, "root_alpha"), .fraction = number(play, "root_fraction")};

    const auto& training = config.at("training");
    run.training_steps = count(training, "steps");
    run.batch_size = count(training, "batch_size");
    run.learning_rate = number(training, "learning_rate");
    run.weight_decay = number(training, "weight_decay");

    const auto& replay = config.at("replay");
    run.replay = {.capacity = count(replay, "capacity"), .seed = run.seed};
    run.mix = {number(replay, "teacher_weight"), number(replay, "latest_weight"),
               number(replay, "older_weight")};

    const auto& evaluation = config.at("evaluation");
    auto& match = settings.evaluation;
    match.device = run.device;
    match.opening_pairs = count(evaluation, "pairs", 1, 50);
    match.mcts.simulation_limit = count(evaluation, "simulations");
    match.mcts.seed = run.seed;
    match.alpha_beta.node_limit = count(evaluation, "node_limit", 2);
    match.alpha_beta.max_depth =
        count(evaluation, "alpha_beta_depth", 1, std::numeric_limits<int>::max());

    const auto& policy = config.at("promotion");
    run.promotion = {count(policy, "minimum_pairs"), number(policy, "minimum_mean_margin")};
    run.validate();
    return settings;
}
} // namespace pretahovana::cli
