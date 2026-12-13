#pragma once

#include <players/neural/neural_mcts_player.hpp>
#include <training/self_play/self_play_options.hpp>
#include <training/self_play/teacher_game.hpp>

namespace pretahovana::training {
namespace detail {

template <class Geometry>
GameMetadata<Geometry> teacher_metadata(std::uint64_t game_id,
                                        const SelfPlayOptions<Geometry>& options,
                                        MoveTime move_time) {
    if (!options.model)
        throw std::invalid_argument("Neural self-play requires a frozen model");
    options.noise.validate();
    auto metadata = teacher_metadata<Geometry>(game_id, options.mcts, move_time, true);
    std::ostringstream settings;
    settings.imbue(std::locale::classic());
    settings << std::setprecision(std::numeric_limits<double>::max_digits10)
             << " root_alpha=" << options.noise.alpha
             << " root_fraction=" << options.noise.fraction;
    if (options.checkpoint_crc32)
        settings << " checkpoint_crc32=" << *options.checkpoint_crc32;
    metadata.teacher += settings.str();
    metadata.model = options.model->model_id();
    return metadata;
}

} // namespace detail

// Both seats search with the same frozen checkpoint for the entire game.
template <class Geometry>
std::optional<TrainingGame<Geometry>>
collect_teacher_game(std::uint64_t game_id, std::uint32_t opening_seed,
                     const SelfPlayOptions<Geometry>& options,
                     const std::function<bool()>& should_stop = {},
                     std::optional<std::chrono::milliseconds> move_time = std::nullopt) {
    auto metadata = detail::teacher_metadata<Geometry>(game_id, options, move_time);
    NeuralMctsPlayer<Geometry> player(options.mcts.search, options.model, options.mcts.node_limit,
                                      options.noise);
    return detail::play_mcts_game(std::move(metadata), opening_seed, options.mcts, player,
                                  should_stop, move_time);
}

} // namespace pretahovana::training
