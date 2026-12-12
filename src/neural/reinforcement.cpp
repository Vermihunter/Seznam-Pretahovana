#include <neural/reinforcement.hpp>
#include <neural/torch_policy_value_predictor.hpp>
#include <neural/training_metrics_json.hpp>
#include "training_step.hpp"

#include <ATen/core/grad_mode.h>
#include <fstream>

namespace pretahovana::neural {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;

Json read_json(const fs::path& path) {
    return Json::parse(std::ifstream(path));
}

// A phase becomes visible only after its artifacts are ready. The run lock owns the staging name.
void publish(const fs::path& path, const Json& value) {
    auto staging = path;
    staging += ".tmp";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(staging);
    out << value.dump(2) << '\n';
    out.close();
    fs::rename(staging, path);
}

Json identity(const ModelCheckpoint& checkpoint) {
    return {{"model", checkpoint.model_id}, {"crc32", checkpoint.payload_crc32}};
}

ModelCheckpoint load_checked(const fs::path& path, const Json& expected) {
    auto checkpoint = load_model_checkpoint(path);
    if (identity(checkpoint) != expected) throw std::runtime_error("Checkpoint changed: " + path.string());
    return checkpoint;
}

void validate(const ReinforcementOptions& options) {
    if (!options.iterations || !options.games || !options.workers || !options.training_steps ||
        !options.batch_size || !options.replay.capacity)
        throw std::invalid_argument("Iterations, games, workers, training steps, batch size and replay capacity must be positive");
    options.self_play.search.validate();
    options.noise.validate();
    training::validate_temperature(options.self_play.temperature.initial);
    if (options.self_play.search.endgame_empties || options.self_play.node_limit < 2)
        throw std::invalid_argument("Self-play needs root visits on every turn");
    if (!std::isfinite(options.learning_rate) || options.learning_rate <= 0 ||
        !std::isfinite(options.weight_decay) || options.weight_decay < 0)
        throw std::invalid_argument("Invalid reinforcement optimizer settings");
    const auto mix = options.mix;
    for (double weight : {mix.teacher, mix.latest, mix.older}) {
        if (!std::isfinite(weight) || weight < 0) throw std::invalid_argument("Invalid replay mixture");
    }
    if (!mix.teacher && !mix.latest && !mix.older) throw std::invalid_argument("Replay mixture needs a positive weight");
}

Json run_plan(const ReinforcementOptions& options, const Json& initial, const training::DatasetSplit<>* seed_data) {
    const auto& search = options.self_play.search;
    const auto& cutoff = options.self_play.temperature.greedy_from_ply;
    return {{"format", "pretahovana-reinforcement-v1"}, {"initial", initial}, {"games", options.games}, {"seed", options.seed},
        {"search", {{"puct", search.uct_exploration}, {"seed", search.seed}, {"simulations", search.simulation_limit},
                    {"nodes", options.self_play.node_limit}, {"sample_visits", options.self_play.sample_visits},
                    {"temperature", options.self_play.temperature.initial}, {"greedy_from_ply", cutoff ? Json(*cutoff) : Json(nullptr)},
                    {"root_alpha", options.noise.alpha}, {"root_fraction", options.noise.fraction}}},
        {"replay", {{"capacity", options.replay.capacity}, {"seed", options.replay.seed},
                    {"mixture", {options.mix.teacher, options.mix.latest, options.mix.older}}}},
        {"training", {{"steps", options.training_steps}, {"batch_size", options.batch_size}, {"learning_rate", options.learning_rate},
                      {"weight_decay", options.weight_decay}, {"device", options.device.str()}}},
        {"seed_data", seed_data ? seed_data->manifest() : Json(nullptr)}};
}

std::optional<Json> generate(const fs::path& directory, unsigned iteration, ModelCheckpoint champion,
        const ReinforcementOptions& options, training::ReplayBuffer<>& replay, std::stop_token stop) {
    const auto parent = identity(champion);
    auto model = std::make_shared<TorchPolicyValuePredictor<>>(
        std::move(champion.network), options.device, champion.model_id);
    const auto offset = (iteration - 1) * options.games;
    training::SelfPlayGenerationOptions<> self_play{
        .games = options.games, .workers = options.workers, .seed = options.seed + offset,
        .teacher = {options.self_play, options.noise, model, champion.payload_crc32}};
    self_play.teacher.mcts.search.seed += offset;
    const auto dataset = directory / "games";
    const auto result = training::generate_self_play_dataset(dataset, self_play, stop);
    if (stop.stop_requested()) return std::nullopt;
    replay.ingest_self_play(dataset, iteration); // Safe to retry after an interruption.
    return Json{{"champion", parent}, {"games", result.generated + result.resumed},
                {"positions", result.samples}, {"replay_positions", replay.size()}};
}

std::optional<Json> train_candidate(const fs::path& destination, unsigned iteration, ModelCheckpoint champion,
        const ReinforcementOptions& options, const training::ReplayBuffer<>& replay, std::stop_token stop) {
    // A separate checkpoint load gives the optimizer its own copy of the champion weights.
    auto& candidate = *champion.network;
    const SupervisedOptions fit{.learning_rate = options.learning_rate, .weight_decay = options.weight_decay,
                                .device = options.device, .batches = {.batch_size = options.batch_size}};
    auto optimizer = make_supervised_optimizer(candidate, fit);
    candidate.train();
    at::AutoGradMode enable_grad(true);
    // Re-entering an interrupted phase draws the same batches from the unchanged replay window.
    std::seed_seq seed{options.replay.seed, static_cast<std::uint32_t>(iteration)};
    std::mt19937_64 rng(seed);
    const auto parameters = candidate.parameters();
    SplitMetrics totals;
    for (unsigned step = 0; step < options.training_steps; ++step) {
        if (stop.stop_requested()) return std::nullopt;
        const auto batch = encode_replay_batch(replay.sample_batch(options.batch_size, options.mix, true, rng));
        detail::run_batch(candidate, batch, fit, parameters, &optimizer, totals);
    }
    if (stop.stop_requested()) return std::nullopt;
    candidate.eval();
    const auto id = "candidate-" + std::to_string(iteration) + "-from-" + std::to_string(champion.payload_crc32);
    save_model_checkpoint(destination, candidate, id);
    return Json{{"candidate", identity(load_model_checkpoint(destination))}, {"metrics", detail::mean_metrics(totals)}};
}

} // namespace

std::vector<ReinforcementIteration> run_reinforcement(const fs::path& run, const fs::path& initial_champion,
        const ReinforcementOptions& options, const CandidateEvaluation& evaluate, std::stop_token stop,
        const training::DatasetSplit<>* seed_data) {
    validate(options);
    auto champion = fs::canonical(initial_champion);
    auto parent = identity(load_model_checkpoint(champion));
    fs::create_directories(run);
    training::RunLock lock(run);
    const auto plan = run_plan(options, parent, seed_data);
    const auto plan_path = run / "run.json";
    if (fs::exists(plan_path)) {
        if (read_json(plan_path) != plan) throw std::invalid_argument("Reinforcement settings or initial checkpoint changed");
    } else {
        for (const auto& entry : fs::directory_iterator(run)) {
            if (entry.path().filename() != "run.json.tmp") throw std::invalid_argument("New run needs an empty directory");
        }
        publish(plan_path, plan);
    }
    if (fs::exists(run / "iteration-1/generated.json") && !fs::exists(run / "replay/replay.json"))
        throw std::runtime_error("Missing replay index for an existing run");
    training::ReplayBuffer<> replay(run / "replay", options.replay);
    if (seed_data) replay.ingest(*seed_data, 0);

    std::vector<ReinforcementIteration> report;
    for (unsigned index = 0; index < options.iterations && !stop.stop_requested(); ++index) {
        const auto iteration = index + 1;
        const auto directory = fs::absolute(run / ("iteration-" + std::to_string(iteration)));
        fs::create_directory(directory);
        const auto generated = directory / "generated.json";
        if (!fs::exists(generated)) {
            auto result = generate(directory, iteration, load_checked(champion, parent), options, replay, stop);
            if (!result) break;
            publish(generated, *result);
        }
        const auto generation = read_json(generated);
        if (generation.at("champion") != parent) throw std::runtime_error("Self-play champion identity mismatch");
        if (stop.stop_requested()) break;

        const auto candidate = directory / "candidate.pt";
        const auto trained = directory / "trained.json";
        if (!fs::exists(trained)) {
            auto result = train_candidate(candidate, iteration, load_checked(champion, parent), options, replay, stop);
            if (!result) break;
            publish(trained, *result);
        }
        const auto training = read_json(trained);
        const auto& candidate_id = training.at("candidate");
        load_checked(candidate, candidate_id);
        auto& current = report.emplace_back(ReinforcementIteration{
            iteration, champion, candidate, generation.at("games"), generation.at("positions"),
            generation.at("replay_positions"), training.at("metrics").get<SplitMetrics>(), std::nullopt});

        const auto evaluated = directory / "evaluated.json";
        if (!fs::exists(evaluated)) {
            if (!evaluate || stop.stop_requested()) break;
            const auto decision = evaluate(current, stop);
            if (!decision || stop.stop_requested()) break;
            publish(evaluated, {{"champion", parent}, {"candidate", candidate_id}, {"promoted", *decision}});
        }
        const auto decision = read_json(evaluated);
        if (decision.at("champion") != parent || decision.at("candidate") != candidate_id)
            throw std::runtime_error("Evaluation checkpoint identity mismatch");
        current.promoted = decision.at("promoted").get<bool>();
        if (*current.promoted) {
            champion = candidate;
            parent = candidate_id;
        }
    }
    return report;
}

} // namespace pretahovana::neural
