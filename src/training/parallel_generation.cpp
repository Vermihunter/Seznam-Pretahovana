#include <training/parallel_generation.hpp>
#include <training/teacher_game.hpp>

#include "dataset_files.hpp"

#include <atomic>
#include <cerrno>
#include <fcntl.h>
#include <future>
#include <mutex>
#include <sys/file.h>
#include <unistd.h>

namespace pretahovana::training {
namespace fs = std::filesystem;
namespace {

// The OS releases the directory lock even if a generator is killed.
class RunLock {
public:
    explicit RunLock(const fs::path& directory) {
        fs::create_directory(directory);
        fd_ = open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd_ < 0) throw std::system_error(errno, std::generic_category(), "Open generation directory");
        if (flock(fd_, LOCK_EX | LOCK_NB) < 0) {
            const int error = errno;
            close(fd_);
            throw std::system_error(error, std::generic_category(), "Lock generation directory");
        }
    }
    ~RunLock() { close(fd_); }
    RunLock(const RunLock&) = delete;
    RunLock& operator=(const RunLock&) = delete;
private:
    int fd_;
};

auto game_teacher(const GenerationOptions& options, std::uint32_t id) {
    auto teacher = options.teacher;
    if (auto* mcts = std::get_if<MctsTeacherOptions>(&teacher)) mcts->search.seed += id;
    return teacher;
}

template<class Geometry>
auto expected_metadata(const GenerationOptions& options, std::uint32_t id) {
    return std::visit([&](const auto& teacher) {
        return detail::teacher_metadata<Geometry>(id, teacher, options.move_time);
    }, game_teacher(options, id));
}

// Verify the checksummed game before accepting it as a completed ID.
template<class Geometry>
ShardInfo recover_game(const TrainingDataset<Geometry>& dataset, const GenerationOptions& options, std::uint32_t id) {
    const auto game = dataset.load_game(id);
    const auto expected = expected_metadata<Geometry>(options, id);
    if (game.metadata.seed != std::uint32_t(options.seed + id) || game.metadata.teacher != expected.teacher ||
        game.metadata.budget != expected.budget || game.samples.size() != Geometry::board_size - 4) {
        throw std::runtime_error("Checkpoint does not match teacher game " + std::to_string(id));
    }
    return dataset.index().at(id);
}

template<class Geometry>
ShardInfo checkpoint_game(const fs::path& path, const TrainingGame<Geometry>& game) {
    DatasetWriter<Geometry> writer(path);
    writer.add_game(game.metadata, game.samples);
    writer.publish();
    return TrainingDataset<Geometry>(path).index().at(game.metadata.game_id);
}

// Link each already-verified shard into the final layout. Publishing the manifest commits the run.
// If interrupted here, the checkpoints and any links already made are safe to reuse.
void publish_run(const fs::path& directory, const fs::path& checkpoints, int holes, const ShardIndex& index) {
    for (const auto& [id, info] : index) {
        const auto name = std::to_string(id);
        const auto file = name + ".cbor";
        const auto source = checkpoints / name / file;
        const auto target = directory / file;
        if (!fs::exists(target)) fs::create_hard_link(source, target);
        else if (!fs::equivalent(source, target)) throw std::runtime_error("Conflicting shard: " + target.string());
    }
    const auto temporary = directory / ".manifest.tmp";
    detail::write_manifest(temporary, holes, index);
    fs::rename(temporary, directory / "manifest.json");
    fs::remove_all(checkpoints);
}

} // namespace

template<class Geometry>
GenerationProgress generate_teacher_dataset(const fs::path& directory, const GenerationOptions& options,
        std::stop_token stop, const std::function<void(const GenerationProgress&)>& on_game_saved) {
    if (!options.games || !options.workers) throw std::invalid_argument("Generation needs games and workers");
    const auto base = expected_metadata<Geometry>(options, 0);
    RunLock lock(directory);
    detail::check_generation_plan(directory, options.games, options.seed, Geometry::board_size, base.teacher, base.budget);
    const auto checkpoints = directory / ".games";
    GenerationProgress progress;
    if (fs::exists(directory / "manifest.json")) {
        const TrainingDataset<Geometry> dataset(directory);
        if (dataset.index().size() != options.games) throw std::runtime_error("Published dataset is incomplete");
        for (std::uint32_t id = 0; id < options.games; ++id) {
            progress.samples += recover_game(dataset, options, id).samples;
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
        if (saved.index().size() != 1) throw std::runtime_error("Expected a single-game checkpoint");
        const auto info = recover_game(saved, options, id);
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
                if (slot >= pending.size()) return;
                const auto id = pending[slot];
                auto game = std::visit([&](const auto& teacher) {
                    return collect_teacher_game<Geometry>(id, options.seed + id, teacher, stopping, options.move_time);
                }, game_teacher(options, id));
                if (!game) {
                    if (stopping()) return;
                    throw std::runtime_error("Teacher search produced no target for game " + std::to_string(id));
                }
                const auto info = checkpoint_game(checkpoints / std::to_string(id), *game);
                std::lock_guard guard(reporting);
                index.emplace(id, info);
                ++progress.generated;
                progress.samples += info.samples;
                if (on_game_saved) on_game_saved(progress);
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
        for (std::size_t i = 0; i < count; ++i) workers.push_back(std::async(std::launch::async, work));
        for (auto& worker : workers) worker.get();
    } catch (...) {
        failed.request_stop(); // Also stop already-started workers if launching another fails.
        throw;
    }
    if (index.size() == options.games) publish_run(directory, checkpoints, Geometry::board_size, index);
    return progress;
}

using GenerateDataset = GenerationProgress(const fs::path&, const GenerationOptions&, std::stop_token,
                                           const std::function<void(const GenerationProgress&)>&);
template GenerateDataset generate_teacher_dataset<HexGeometry<1>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<2>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<3>>;
template GenerateDataset generate_teacher_dataset<HexGeometry<4>>;

} // namespace pretahovana::training
