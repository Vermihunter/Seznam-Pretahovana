#pragma once

#include <search/alphabeta/alpha_beta_options.hpp>
#include <training/self_play/self_play_options.hpp>

#include <filesystem>
#include <functional>
#include <stop_token>
#include <variant>

namespace pretahovana::training {

template <class Teacher>
struct DatasetGenerationOptions {
    std::uint32_t games{};
    std::uint32_t workers{1};
    std::uint32_t seed{}; // Opening seed for game zero.
    Teacher teacher;
    std::optional<std::chrono::milliseconds> move_time; // Unset means unlimited offline time.
};

using GenerationOptions =
    DatasetGenerationOptions<std::variant<MctsTeacherOptions, AlphaBetaOptions>>;

template <class Geometry = CompetitionGeometry>
using SelfPlayGenerationOptions = DatasetGenerationOptions<SelfPlayOptions<Geometry>>;

struct GenerationProgress {
    std::uint32_t resumed{};
    std::uint32_t generated{};
    std::uint64_t samples{}; // Includes recovered games.
};

// Collect missing games and publish a dataset when all requested IDs are complete.
// The progress callback runs serially after each newly checkpointed game.
template <class Geometry = CompetitionGeometry>
GenerationProgress
generate_teacher_dataset(const std::filesystem::path& directory, const GenerationOptions& options,
                         std::stop_token stop = {},
                         const std::function<void(const GenerationProgress&)>& on_game_saved = {});

// Generate or resume self-play with one checkpoint identity bound to the entire run.
template <class Geometry = CompetitionGeometry>
GenerationProgress generate_self_play_dataset(
    const std::filesystem::path& directory, const SelfPlayGenerationOptions<Geometry>& options,
    std::stop_token stop = {},
    const std::function<void(const GenerationProgress&)>& on_game_saved = {});

} // namespace pretahovana::training
