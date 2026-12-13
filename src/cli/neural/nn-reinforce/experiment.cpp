#include <cli/neural/nn-reinforce/experiment.hpp>
#include <cli/neural/nn-reinforce/settings.hpp>
#include <neural/model/model_checkpoint.hpp>
#include <training/reinforcement/json_file.hpp>

#include <ATen/Context.h>

#include <iostream>

namespace pretahovana::cli {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr auto format = "pretahovana-reinforcement-experiment-v1";

Json new_experiment(const ExperimentArguments& args) {
    auto config = load_reinforce_config(args.config);
    const auto output = fs::canonical(args.output);
    const auto replay =
        args.replay.empty() ? output / "replay" : fs::weakly_canonical(fs::absolute(args.replay));
    if (fs::exists(replay) && (!fs::is_directory(replay) || !fs::is_empty(replay)))
        throw std::invalid_argument("A new experiment needs an empty replay directory");
    const auto relative = replay.lexically_relative(output);
    const auto top = *relative.begin();
    if (top == "." || top == "run" || top == "experiment.json" || top == "experiment.json.tmp" ||
        top == "bootstrap.pt")
        throw std::invalid_argument("Replay directory overlaps the experiment files");

    Json initial = nullptr;
    if (!args.random) {
        const auto checkpoint = neural::load_model_checkpoint(args.initial);
        initial = {{"path", fs::canonical(args.initial)},
                   {"id", checkpoint.model_id},
                   {"crc32", checkpoint.payload_crc32}};
    }
    std::vector<fs::path> datasets, exclusions;
    std::set<std::uint64_t> excluded_groups;
    for (const auto& path : args.datasets)
        datasets.push_back(fs::canonical(path));
    for (const auto& path : args.exclude_datasets) {
        exclusions.push_back(fs::canonical(path));
        training::TrainingDataset<> dataset(path);
        for (const auto& [id, info] : dataset.index())
            excluded_groups.insert(dataset.load_game(id).metadata.opening_group);
    }
    return {{"format", format},
            {"config", std::move(config)},
            {"iterations", args.iterations.value_or(1)},
            {"initial", initial},
            {"replay", replay},
            {"datasets", datasets},
            {"excluded_datasets", exclusions},
            {"excluded_openings", excluded_groups}};
}

fs::path initial_model(const fs::path& output, const Json& experiment, unsigned seed) {
    const auto snapshot = output / "run/initial.pt";
    if (fs::exists(snapshot))
        return snapshot;
    const auto& initial = experiment.at("initial");
    if (!initial.is_null()) {
        const auto path = initial.at("path").get<fs::path>();
        const auto model = neural::load_model_checkpoint(path);
        if (initial.at("id") != model.model_id || initial.at("crc32") != model.payload_crc32)
            throw std::runtime_error(
                "Initial checkpoint changed before the run snapshot was created");
        return path;
    }
    const auto bootstrap = output / "bootstrap.pt";
    if (!fs::exists(bootstrap)) {
        at::manual_seed(seed);
        neural::PolicyValueNetworkImpl network;
        neural::save_model_checkpoint(bootstrap, network, "random-seed-" + std::to_string(seed));
    }
    return bootstrap;
}
} // namespace

Json run_experiment(const ExperimentArguments& args) {
    if (args.resume && !fs::is_regular_file(args.output / "experiment.json"))
        throw std::invalid_argument("No experiment.json to resume");
    fs::create_directories(args.output);
    training::RunLock lock(args.output);
    const auto output = fs::canonical(args.output);
    const auto manifest = output / "experiment.json";
    if (!args.resume) {
        for (const auto& entry : fs::directory_iterator(output)) {
            if (entry.path().filename() != "experiment.json.tmp")
                throw std::invalid_argument(
                    "New experiment needs an empty output directory. Use --resume for an existing run");
        }
    }

    auto experiment = args.resume ? training::read_json(manifest) : new_experiment(args);
    if (experiment.at("format") != format)
        throw std::invalid_argument("Unknown reinforcement experiment format");
    auto settings = parse_reinforce_config(experiment.at("config"));
    auto& run = settings.training;
    experiment["config"]["device"] = run.device.str(); // Pin the resolved device for resume.
    const auto previous_total = experiment.at("iterations").get<unsigned>();
    run.iterations = args.iterations.value_or(previous_total);
    if (run.iterations < previous_total)
        throw std::invalid_argument("--iterations cannot shorten a saved experiment");
    run.replay_directory = experiment.at("replay").get<fs::path>();
    std::optional<training::DatasetSplit<>> teachers;
    auto sources = experiment.at("datasets").get<std::vector<fs::path>>();
    if (!sources.empty())
        teachers.emplace(std::move(sources), training::SplitOptions{.seed = run.seed});
    if (!args.resume || run.iterations != previous_total) {
        experiment["iterations"] = run.iterations;
        training::publish_json(manifest, experiment);
    }

    const auto upstream = experiment.at("excluded_openings").get<std::set<std::uint64_t>>();
    const auto evaluate = [&](const neural::ReinforcementIteration& current, std::stop_token stop) {
        std::cerr << "Evaluating iteration " << current.iteration << '/' << run.iterations << '\n';
        auto excluded = training::ReplayBuffer<>::training_openings(run.replay_directory);
        excluded.insert(upstream.begin(), upstream.end());
        return neural::evaluate_candidate(current.candidate, current.champion, settings.evaluation,
                                          excluded, stop);
    };
    const auto initial = initial_model(output, experiment, run.seed);
    const auto directory = output / "run";
    const auto iterations = neural::run_reinforcement(directory, initial, run, evaluate, {},
                                                      teachers ? &*teachers : nullptr);
    if (experiment.at("initial").is_null() && fs::exists(directory / "initial.pt"))
        fs::remove(output / "bootstrap.pt");

    const auto champion = training::read_json(directory / "champion.json");
    Json summary = Json::array();
    for (const auto& iteration : iterations) {
        const auto record = iteration.candidate.parent_path() / "evaluated.json";
        const auto decision = training::read_json(record);
        summary.push_back({{"iteration", iteration.iteration},
                           {"games", iteration.games},
                           {"replay_positions", iteration.replay_positions},
                           {"outcome", decision.at("outcome")},
                           {"mean_paired_margin", decision.at("mean_paired_margin")},
                           {"report", record}});
    }
    return {{"champion", directory / champion.at("checkpoint").get<fs::path>()},
            {"replay", run.replay_directory},
            {"iterations", std::move(summary)}};
}
} // namespace pretahovana::cli
