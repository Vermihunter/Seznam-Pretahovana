#include <cli/common/alpha_beta_options.hpp>
#include <cli/common/cli_arguments.hpp>
#include <cli/common/command_output.hpp>
#include <cli/runners.hpp>
#include <neural/inference/device.hpp>
#include <training/reinforcement/candidate_tournament.hpp>
#include <training/reinforcement/replay_buffer.hpp>

#include <charconv>
#include <iostream>

namespace {
using namespace pretahovana;
namespace fs = std::filesystem;
constexpr std::string_view usage =
    R"(nn-evaluate --candidate FILE --champion FILE --replay DIR [options]
  --pairs N              Held-out opening pairs per opponent (default 20, at most 50)
  --simulations N        Simulation cap per MCTS move (default 10000)
  --node-limit N         Common per-move node cap (default 10000)
  --max-depth N          Alpha-beta search depth (default 4)
  --endgame-empties N    Alpha-beta exact endgame threshold (default 0)
  --move-time-ms N       Optional common deadline per move
  --device auto|cpu|cuda Inference device (default cpu)
  --exclude-dataset DIR  Exclude openings from additional data, e.g. pretraining (repeatable)
Writes the complete JSON evaluation report to stdout.
)";

unsigned positive(std::string_view flag, std::string_view value) {
    unsigned result{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, result);
    if (error != std::errc{} || pos != end || !result)
        throw std::invalid_argument("Invalid value for " + std::string(flag));
    return result;
}

struct Arguments {
    fs::path candidate, champion, replay;
    std::vector<fs::path> exclude;
    neural::CandidateTournamentOptions tournament;
};

Arguments parse(int argc, char** argv) {
    Arguments args;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (!seen.insert(flag).second && flag != "--exclude-dataset")
            throw std::invalid_argument("Duplicate " + std::string(flag));
        const auto value = pretahovana::cli::option_value(argc, argv, i, flag);
        if (flag == "--candidate")
            args.candidate = value;
        else if (flag == "--champion")
            args.champion = value;
        else if (flag == "--replay")
            args.replay = value;
        else if (flag == "--exclude-dataset")
            args.exclude.emplace_back(value);
        else if (flag == "--device")
            args.tournament.device = neural::select_device(value);
        else if (flag == "--pairs")
            args.tournament.opening_pairs = positive(flag, value);
        else if (flag == "--simulations")
            args.tournament.mcts.simulation_limit = positive(flag, value);
        else if (flag == "--move-time-ms")
            args.tournament.move_time = std::chrono::milliseconds(positive(flag, value));
        else if (!cli::parse_alpha_beta_option(flag, value, args.tournament.alpha_beta))
            throw std::invalid_argument("Unknown option " + std::string(flag));
    }
    if (args.candidate.empty() || args.champion.empty() || args.replay.empty())
        throw std::invalid_argument("Supply --candidate FILE, --champion FILE and --replay DIR");
    return args;
}
} // namespace

// Run the nn-evaluate command and report its exit status.
int pretahovana::apps::run_nn_evaluate(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << usage;
        return 0;
    }
    try {
        const auto args = parse(argc, argv);
        auto excluded = training::ReplayBuffer<>::training_openings(args.replay);
        for (const auto& source : args.exclude) {
            training::TrainingDataset<> dataset(source);
            for (const auto& [id, info] : dataset.index())
                excluded.insert(dataset.load_game(id).metadata.opening_group);
        }
        auto report =
            neural::evaluate_candidate(args.candidate, args.champion, args.tournament, excluded);
        auto& sources = report.value()["training_sources"];
        sources["replay"] = fs::canonical(args.replay);
        sources["excluded_datasets"] = nlohmann::json::array();
        for (const auto& source : args.exclude)
            sources["excluded_datasets"].push_back(fs::canonical(source));
        std::cout << report.value().dump(2) << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
