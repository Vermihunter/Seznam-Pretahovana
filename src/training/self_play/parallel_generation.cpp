#include "../dataset/dataset_files.hpp"
#include <training/run_lock.hpp>
#include <training/self_play/parallel_generation.hpp>
#include <training/self_play/self_play_game.hpp>

#include <atomic>
#include <future>
#include <mutex>

namespace pretahovana::training {
namespace fs = std::filesystem;
namespace {

MctsTeacherOptions game_teacher(MctsTeacherOptions options, std::uint32_t id) {
    options.search.seed += id;
    return options;
}

AlphaBetaOptions game_teacher(const AlphaBetaOptions& options, std::uint32_t) {
    return options;
}

template <class Geometry>
SelfPlayOptions<Geometry> game_teacher(SelfPlayOptions<Geometry> options, std::uint32_t id) {
    options.mcts.search.seed += id;
    return options;
}

// Verify the checksummed game before accepting it as a completed ID.
template <class Geometry>
ShardInfo recover_game(const TrainingDataset<Geometry>& dataset,
                       const GameMetadata<Geometry>& expected, std::uint32_t seed) {
    const auto id = expected.game_id;
    const auto game = dataset.load_game(id);
    if (game.metadata.seed != seed || game.metadata.model != expected.model ||
        game.metadata.teacher != expected.teacher || game.metadata.budget != expected.budget ||
        game.samples.size() != Geometry::board_size - 4) {
        throw std::runtime_error("Checkpoint does not match teacher game " + std::to_string(id));
    }
    return dataset.index().at(id);
}

template <class Geometry>
ShardInfo checkpoint_game(const fs::path& path, const TrainingGame<Geometry>& game) {
    DatasetWriter<Geometry> writer(path);
    writer.add_game(game.metadata, game.samples);
    writer.publish();
    return TrainingDataset<Geometry>(path).index().at(game.metadata.game_id);
}

// Link each already-verified shard into the final layout. Publishing the manifest commits the run.
// If interrupted here, the checkpoints and any links already made are safe to reuse.
void publish_run(const fs::path& directory, const fs::path& checkpoints, int holes,
                 const ShardIndex& index) {
    for (const auto& [id, info] : index) {
        const auto name = std::to_string(id);
        const auto file = name + ".cbor";
        const auto source = checkpoints / name / file;
        const auto target = directory / file;
        if (!fs::exists(target))
            fs::create_hard_link(source, target);
        else if (!fs::equivalent(source, target))
            throw std::runtime_error("Conflicting shard: " + target.string());
    }
    const auto temporary = directory / ".manifest.tmp";
    detail::write_manifest(temporary, holes, index);
    fs::rename(temporary, directory / "manifest.json");
    fs::remove_all(checkpoints);
}

template <class Geometry, class Options, class Teacher>
GenerationProgress
generate_games(const fs::path& directory, const Options& options, const Teacher& teacher,
               std::stop_token stop,
               const std::function<void(const GenerationProgress&)>& on_game_saved) {
    if (!options.games || !options.workers)
        throw std::invalid_argument("Generation needs games and workers");
    const auto expected = [&](std::uint32_t id) {
        return detail::teacher_metadata<Geometry>(id, game_teacher(teacher, id), options.move_time);
    };
    const auto base = expected(0);
    RunLock lock(directory);
    detail::check_generation_plan(directory, options.games, options.seed, Geometry::board_size,
                                  base.teacher, base.budget, base.model);
    const auto checkpoints = directory / ".games";
    GenerationProgress progress;
    if (fs::exists(directory / "manifest.json")) {
        const TrainingDataset<Geometry> dataset(directory);
        if (dataset.index().size() != options.games)
            throw std::runtime_error("Published dataset is incomplete");
        for (std::uint32_t id = 0; id < options.games; ++id) {
            progress.samples += recover_game(dataset, expected(id), options.seed + id).samples;
            ++progress.resumed;
        }
        fs::remove_all(checkpoints); // A process may have exited just after publishing.
        return progress;
    }

    fs::create_directory(checkpoints);
    ShardIndex index;
    std::vector<std::uint32_t> pending;
    for (std::uint32_t id = 0; id < options.games; ++id) {
        const auto path = checkpoints / std::to_string(id);
        if (!fs::exists(path)) {
            pending.push_back(id);
            continue;
        }
        const TrainingDataset<Geometry> saved(path);
        if (saved.index().size() != 1)
            throw std::runtime_error("Expected a single-game checkpoint");
        const auto info = recover_game(saved, expected(id), options.seed + id);
        index.emplace(id, info);
        progress.samples += info.samples;
        ++progress.resumed;
    }

    std::atomic_size_t next{};
    std::stop_source failed;
    const auto stopping = [&] { return stop.stop_requested() || failed.stop_requested(); };
    std::mutex reporting;
    const auto work = [&] {
        try {
            while (!stopping()) {
                const auto slot = next.fetch_add(1);
                if (slot >= pending.size())
                    return;
                const auto id = pending[slot];
                auto game = collect_teacher_game<Geometry>(
                    id, options.seed + id, game_teacher(teacher, id), stopping, options.move_time);
                if (!game) {
                    if (stopping())
                        return;
                    throw std::runtime_error("Teacher search produced no target for game " +
                                             std::to_string(id));
                }
                const auto info = checkpoint_game(checkpoints / std::to_string(id), *game);
                std::lock_guard guard(reporting);
                index.emplace(id, info);
                ++progress.generated;
                progress.samples += info.samples;
                if (on_game_saved)
                    on_game_saved(progress);
            }
        } catch (...) {
            failed.request_stop();
            throw;
        }
    };

    const auto count = std::min<std::size_t>(options.workers, pending.size());
    std::vector<std::future<void>> workers;
    workers.reserve(count);
    try {
        for (std::size_t i = 0; i < count; ++i)
            workers.push_back(std::async(std::launch::async, work));
        for (auto& worker : workers)
            worker.get();
    } catch (...) {
        failed.request_stop(); // Also stop already-started workers if launching another fails.
        throw;
    }
    if (index.size() == options.games)
        publish_run(directory, checkpoints, Geometry::board_size, index);
    return progress;
}

} // namespace

template <class Geometry>
GenerationProgress
generate_teacher_dataset(const fs::path& directory, const GenerationOptions& options,
                         std::stop_token stop,
                         const std::function<void(const GenerationProgress&)>& on_game_saved) {
    return std::visit(
        [&](const auto& teacher) {
            return generate_games<Geometry>(directory, options, teacher, stop, on_game_saved);
        },
        options.teacher);
}

template <class Geometry>
GenerationProgress
generate_self_play_dataset(const fs::path& directory,
                           const SelfPlayGenerationOptions<Geometry>& options, std::stop_token stop,
                           const std::function<void(const GenerationProgress&)>& on_game_saved) {
    return generate_games<Geometry>(directory, options, options.teacher, stop, on_game_saved);
}

template <class G>
using GenerateSelfPlay = GenerationProgress(const fs::path&, const SelfPlayGenerationOptions<G>&,
                                            std::stop_token,
                                            const std::function<void(const GenerationProgress&)>&);
template GenerateSelfPlay<HexGeometry<1>> generate_self_play_dataset<HexGeometry<1>>;
template GenerateSelfPlay<HexGeometry<2>> generate_self_play_dataset<HexGeometry<2>>;
template GenerateSelfPlay<HexGeometry<3>> generate_self_play_dataset<HexGeometry<3>>;
template GenerateSelfPlay<HexGeometry<4>> generate_self_play_dataset<HexGeometry<4>>;

using GenerateDataset = GenerationProgress(const fs::path&, const GenerationOptions&,
                                           std::stop_token,
                                           const std::function<void(const GenerationProgress&)>&);
template GenerateDataset generate_teacher_dataset<HexGeometry<1>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<2>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<3>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<4>>;

} // namespace pretahovana::training
