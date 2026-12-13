#include "../supervised/training_step.hpp"
#include <neural/inference/torch_policy_value_predictor.hpp>
#include <training/reinforcement/json_file.hpp>
#include <training/reinforcement/reinforcement.hpp>
#include <training/supervised/training_metrics_json.hpp>

#include <ATen/core/grad_mode.h>

namespace pretahovana::neural {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;

using training::publish_json;
using training::read_json;

// Identify frozen weights by both model name and payload checksum.
Json identity(const ModelCheckpoint& checkpoint) {
    return {{"model", checkpoint.model_id}, {"crc32", checkpoint.payload_crc32}};
}

// Verify a checkpoint before using it as a parent or candidate.
ModelCheckpoint load_checked(const fs::path& path, const Json& expected) {
    auto checkpoint = load_model_checkpoint(path);
    if (identity(checkpoint) != expected) {
        throw std::runtime_error("Checkpoint changed: " + path.string());
    }
    return checkpoint;
}

} // namespace

// Validate generation, optimization and replay limits before opening the run.
void ReinforcementOptions::validate() const {
    if (!iterations || !games || !workers || !training_steps || !batch_size || !replay.capacity) {
        throw std::invalid_argument(
            "Iterations, games, workers, training steps, batch size and replay capacity must be positive");
    }
    promotion.validate();
    self_play.search.validate();
    noise.validate();
    training::validate_temperature(self_play.temperature.initial);
    if (self_play.search.endgame_empties || self_play.node_limit < 2) {
        throw std::invalid_argument("Self-play needs root visits on every turn");
    }
    if (!std::isfinite(learning_rate) || learning_rate <= 0 || !std::isfinite(weight_decay) ||
        weight_decay < 0) {
        throw std::invalid_argument("Invalid reinforcement optimizer settings");
    }

    for (double weight : {mix.teacher, mix.latest, mix.older}) {
        if (!std::isfinite(weight) || weight < 0) {
            throw std::invalid_argument("Invalid replay mixture");
        }
    }
    if (!mix.teacher && !mix.latest && !mix.older) {
        throw std::invalid_argument("Replay mixture needs a positive weight");
    }
}

namespace {
// Record the settings that must stay consistent across resumed iterations.
Json run_plan(const ReinforcementOptions& options, const Json& initial,
              const training::DatasetSplit<>* seed_data) {
    const auto& search = options.self_play.search;
    const auto& cutoff = options.self_play.temperature.greedy_from_ply;
    return {{"format", "pretahovana-reinforcement-v1"},
            {"initial", initial},
            {"games", options.games},
            {"seed", options.seed},
            {"search",
             {{"puct", search.uct_exploration},
              {"seed", search.seed},
              {"simulations", search.simulation_limit},
              {"nodes", options.self_play.node_limit},
              {"sample_visits", options.self_play.sample_visits},
              {"temperature", options.self_play.temperature.initial},
              {"greedy_from_ply", cutoff ? Json(*cutoff) : Json(nullptr)},
              {"root_alpha", options.noise.alpha},
              {"root_fraction", options.noise.fraction}}},
            {"replay",
             {{"capacity", options.replay.capacity},
              {"seed", options.replay.seed},
              {"mixture", {options.mix.teacher, options.mix.latest, options.mix.older}}}},
            {"training",
             {{"steps", options.training_steps},
              {"batch_size", options.batch_size},
              {"learning_rate", options.learning_rate},
              {"weight_decay", options.weight_decay},
              {"device", options.device.str()}}},
            {"seed_data", seed_data ? seed_data->manifest() : Json(nullptr)}};
}

// Persist the thresholds used to judge candidate tournaments.
Json policy_settings(const PromotionPolicy& policy) {
    return {{"minimum_pairs", policy.minimum_pairs},
            {"minimum_mean_margin", policy.minimum_mean_margin}};
}

// The iteration journal is authoritative. The pointer can be rebuilt after a crash between renames.
Json champion_pointer(unsigned iteration, const Json& id) {
    const fs::path file = iteration
                              ? fs::path("iteration-" + std::to_string(iteration)) / "candidate.pt"
                              : fs::path("initial.pt");
    return {{"iteration", iteration}, {"checkpoint", file}, {"identity", id}};
}

// Replay consecutive decision journals to repair a stale champion pointer.
void recover_pointer(const fs::path& run, const Json& initial) {
    auto pointer = champion_pointer(0, initial);
    for (unsigned i = 1;; ++i) {
        const auto journal = run / ("iteration-" + std::to_string(i)) / "evaluated.json";
        if (!fs::exists(journal)) {
            break;
        }
        const auto decision = read_json(journal);
        if (decision.at("champion") != pointer.at("identity")) {
            throw std::runtime_error("Broken champion history: " + journal.string());
        }
        if (decision.at("promoted").get<bool>()) {
            pointer = champion_pointer(i, decision.at("candidate"));
        }
    }
    const auto path = run / "champion.json";
    if (!fs::exists(path) || read_json(path) != pointer) {
        load_checked(run / pointer.at("checkpoint").get<fs::path>(), pointer.at("identity"));
        publish_json(path, pointer);
    }
}

// Verify tournament identities and record the evidence for promotion.
Json promotion_record(const ReinforcementIteration& current, const Json& parent,
                      const Json& candidate, const PromotionPolicy& policy, Json tournament) {
    // Confirm each tournament seat used the expected checkpoint.
    const auto check_identity = [&](const char* player, const Json& expected) {
        const auto& id = tournament.at(player);
        if (id.at("id") != expected.at("model") || id.at("crc32") != expected.at("crc32")) {
            throw std::runtime_error(std::string("Tournament checkpoint mismatch: ") + player);
        }
    };
    check_identity("candidate", candidate);
    check_identity("champion", parent);
    const auto decision = assess_promotion(tournament, policy);
    using Outcome = PromotionDecision::Outcome;
    const bool accepted = decision.outcome == Outcome::accepted;
    const auto outcome = accepted                                ? "accepted"
                         : decision.outcome == Outcome::rejected ? "rejected"
                                                                 : "inconclusive";
    return {{"iteration", current.iteration},
            {"champion", parent},
            {"candidate", candidate},
            {"promoted", accepted},
            {"outcome", outcome},
            {"pairs", decision.pairs},
            {"mean_paired_margin", decision.mean_margin},
            {"policy", policy_settings(policy)},
            {"tournament", std::move(tournament)}};
}

// Generate games with frozen champion weights and ingest them into replay.
std::optional<Json> generate(const fs::path& directory, unsigned iteration,
                             ModelCheckpoint champion, const ReinforcementOptions& options,
                             training::ReplayBuffer<>& replay, std::stop_token stop) {
    const auto parent = identity(champion);
    auto model = std::make_shared<TorchPolicyValuePredictor<>>(std::move(champion.network),
                                                               options.device, champion.model_id);
    const auto offset = (iteration - 1) * options.games;
    training::SelfPlayGenerationOptions<> self_play{
        .games = options.games,
        .workers = options.workers,
        .seed = options.seed + offset,
        .teacher = {options.self_play, options.noise, model, champion.payload_crc32}};
    self_play.teacher.mcts.search.seed += offset;
    const auto dataset = directory / "games";
    const auto result = training::generate_self_play_dataset(dataset, self_play, stop);
    if (stop.stop_requested()) {
        return std::nullopt;
    }
    replay.ingest_self_play(dataset, iteration); // Safe to retry after an interruption.
    return Json{{"champion", parent},
                {"games", result.generated + result.resumed},
                {"positions", result.samples},
                {"replay_positions", replay.size()}};
}

// Train independent candidate weights using an iteration-seeded replay stream.
std::optional<Json> train_candidate(const fs::path& destination, unsigned iteration,
                                    ModelCheckpoint champion, const ReinforcementOptions& options,
                                    const training::ReplayBuffer<>& replay, std::stop_token stop) {
    // A separate checkpoint load gives the optimizer its own copy of the champion weights.
    auto& candidate = *champion.network;
    const SupervisedOptions fit{.learning_rate = options.learning_rate,
                                .weight_decay = options.weight_decay,
                                .device = options.device,
                                .batches = {.batch_size = options.batch_size}};
    auto optimizer = make_supervised_optimizer(candidate, fit);
    candidate.train();
    at::AutoGradMode enable_grad(true);
    // Re-entering an interrupted phase draws the same batches from the unchanged replay window.
    std::seed_seq seed{options.replay.seed, static_cast<std::uint32_t>(iteration)};
    std::mt19937_64 rng(seed);
    const auto parameters = candidate.parameters();
    SplitMetrics totals;
    for (unsigned step = 0; step < options.training_steps; ++step) {
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        const auto batch =
            encode_replay_batch(replay.sample_batch(options.batch_size, options.mix, true, rng));
        detail::run_batch(candidate, batch, fit, parameters, &optimizer, totals);
    }
    if (stop.stop_requested()) {
        return std::nullopt;
    }
    candidate.eval();
    const auto id = "candidate-" + std::to_string(iteration) + "-from-" +
                    std::to_string(champion.payload_crc32);
    save_model_checkpoint(destination, candidate, id);
    return Json{{"candidate", identity(load_model_checkpoint(destination))},
                {"metrics", detail::mean_metrics(totals)}};
}

// Validate the resume settings or publish the plan before creating any run artifacts.
void prepare_run_plan(const fs::path& run, const fs::path& replay_path,
                      const ReinforcementOptions& options, const Json& parent,
                      const training::DatasetSplit<>* seed_data) {
    auto plan = run_plan(options, parent, seed_data);
    if (!options.replay_directory.empty()) {
        plan["replay"]["directory"] = replay_path;
    }
    const auto legacy_plan = plan;
    plan["promotion"] = policy_settings(options.promotion);
    const auto plan_path = run / "run.json";
    if (fs::exists(plan_path)) {
        const auto existing = read_json(plan_path);
        if (existing == legacy_plan) {
            publish_json(plan_path, plan);
        } else if (existing != plan) {
            throw std::invalid_argument("Reinforcement settings or initial checkpoint changed");
        }
    } else {
        for (const auto& entry : fs::directory_iterator(run)) {
            if (entry.path().filename() != "run.json.tmp") {
                throw std::invalid_argument("New run needs an empty directory");
            }
        }
        publish_json(plan_path, plan);
    }
}

// Verify the initial checkpoint before publishing its staged copy.
void prepare_initial_checkpoint(const fs::path& champion, const fs::path& parent_source,
                                const Json& parent) {
    if (!fs::exists(champion)) {
        const auto staging = champion.parent_path() / "initial.pt.tmp";
        fs::copy_file(parent_source, staging, fs::copy_options::overwrite_existing);
        load_checked(staging, parent);
        fs::rename(staging, champion);
    } else {
        load_checked(champion, parent);
    }
}

// Bind an external replay directory to this run while the caller holds its writer lock.
void claim_replay_directory(const fs::path& run, const fs::path& replay_path,
                            const training::ReplayBuffer<>& replay) {
    // Check ownership under the replay writer lock, before either run can ingest games.
    const auto owner = replay_path / "owner.json";
    const auto location = fs::canonical(run);
    if (fs::exists(owner)) {
        if (read_json(owner).get<fs::path>() != location) {
            throw std::invalid_argument("Replay directory belongs to another run");
        }
    } else {
        if (replay.size()) {
            throw std::invalid_argument("External replay directory already contains games");
        }
        publish_json(owner, location);
    }
}

// Reuse completed work on resume and publish a new phase record only after success.
template <class Work>
std::optional<Json> resume_phase(const fs::path& path, Work work) {
    if (!fs::exists(path)) {
        auto result = work();
        if (!result) {
            return std::nullopt;
        }
        publish_json(path, *result);
    }

    return read_json(path);
}

// Record the decision before advancing the champion pointer so recovery can replay it.
std::optional<bool> evaluate_candidate(const fs::path& run, const ReinforcementIteration& current,
                                       const Json& parent, const Json& candidate_id,
                                       const PromotionPolicy& policy,
                                       const CandidateEvaluation& evaluate, std::stop_token stop) {
    const auto evaluated = current.candidate.parent_path() / "evaluated.json";
    if (!fs::exists(evaluated)) {
        if (!evaluate || stop.stop_requested()) {
            return std::nullopt;
        }
        auto tournament = evaluate(current, stop);
        if (!tournament || stop.stop_requested()) {
            return std::nullopt;
        }
        auto record =
            promotion_record(current, parent, candidate_id, policy, std::move(*tournament));
        publish_json(evaluated, record);
        if (record.at("promoted").get<bool>()) {
            publish_json(run / "champion.json", champion_pointer(current.iteration, candidate_id));
        }
    }
    const auto decision = read_json(evaluated);
    if (decision.at("champion") != parent || decision.at("candidate") != candidate_id) {
        throw std::runtime_error("Evaluation checkpoint identity mismatch");
    }
    return decision.at("promoted").get<bool>();
}

// Complete one journaled iteration and advance the parent only after an accepted promotion.
std::optional<ReinforcementIteration>
run_iteration(const fs::path& run, unsigned iteration, const ReinforcementOptions& options,
              training::ReplayBuffer<>& replay, fs::path& champion, Json& parent,
              const CandidateEvaluation& evaluate, std::stop_token stop) {
    const auto directory = fs::absolute(run / ("iteration-" + std::to_string(iteration)));
    fs::create_directory(directory);
    // A resumed iteration must use the same parent that generated its replay positions.
    const auto generation = resume_phase(directory / "generated.json", [&] {
        return generate(directory, iteration, load_checked(champion, parent), options, replay,
                        stop);
    });
    if (!generation) {
        return std::nullopt;
    }
    if (generation->at("champion") != parent) {
        throw std::runtime_error("Self-play champion identity mismatch");
    }
    if (stop.stop_requested()) {
        return std::nullopt;
    }

    // Load fresh champion weights only when there is no completed candidate on disk.
    const auto candidate = directory / "candidate.pt";
    const auto training = resume_phase(directory / "trained.json", [&] {
        return train_candidate(candidate, iteration, load_checked(champion, parent), options,
                               replay, stop);
    });
    if (!training) {
        return std::nullopt;
    }

    const auto& candidate_id = training->at("candidate");
    load_checked(candidate, candidate_id);
    ReinforcementIteration current{iteration,
                                   champion,
                                   candidate,
                                   generation->at("games"),
                                   generation->at("positions"),
                                   generation->at("replay_positions"),
                                   training->at("metrics").get<SplitMetrics>(),
                                   std::nullopt};

    current.promoted =
        evaluate_candidate(run, current, parent, candidate_id, options.promotion, evaluate, stop);
    if (current.promoted.value_or(false)) {
        champion = candidate;
        parent = candidate_id;
    }

    return current;
}

} // namespace

// Resume generation, optimization and promotion under the run writer lock.
std::vector<ReinforcementIteration>
run_reinforcement(const fs::path& run, const fs::path& initial_champion,
                  const ReinforcementOptions& options, const CandidateEvaluation& evaluate,
                  std::stop_token stop, const training::DatasetSplit<>* seed_data) {
    options.validate();
    fs::create_directories(run);
    training::RunLock lock(run);
    auto champion = fs::absolute(run / "initial.pt");
    // Snapshot the initial model once. Subsequent iterations retain every checkpoint in this run.
    const auto parent_source =
        fs::exists(champion) && !fs::exists(initial_champion) ? champion : initial_champion;
    auto parent = identity(load_model_checkpoint(parent_source));
    const auto replay_path = options.replay_directory.empty()
                                 ? run / "replay"
                                 : fs::weakly_canonical(options.replay_directory);
    prepare_run_plan(run, replay_path, options, parent, seed_data);
    prepare_initial_checkpoint(champion, parent_source, parent);
    recover_pointer(run, parent);
    if (fs::exists(run / "iteration-1/generated.json") &&
        !fs::exists(replay_path / "replay.json")) {
        throw std::runtime_error("Missing replay index for an existing run");
    }

    // Open the replay writer before checking ownership or ingesting seed games.
    fs::create_directories(replay_path);
    training::ReplayBuffer<> replay(replay_path, options.replay);
    if (!options.replay_directory.empty()) {
        claim_replay_directory(run, replay_path, replay);
    }
    if (seed_data) {
        replay.ingest(*seed_data, 0);
    }

    std::vector<ReinforcementIteration> report;
    for (unsigned index = 0; index < options.iterations && !stop.stop_requested(); ++index) {
        auto current =
            run_iteration(run, index + 1, options, replay, champion, parent, evaluate, stop);
        if (!current) {
            break;
        }

        // A trained candidate awaiting evaluation still belongs in the report.
        report.push_back(std::move(*current));
        if (!report.back().promoted.has_value()) {
            break;
        }
    }
    return report;
}

} // namespace pretahovana::neural
