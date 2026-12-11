#include <neural/training_batch.hpp>
#include <neural/board_encoding.hpp>
#include <neural/legal_move_mask.hpp>
#include <training/symmetry_augmentation.hpp>

#include <algorithm>
#include <random>

namespace pretahovana::neural {
namespace {
template<class Geometry>
struct IndexedSample {
    std::size_t game;
    training::TrainingSample<Geometry> sample;
};

template<class Geometry>
TrainingBatch encode_batch(const std::vector<IndexedSample<Geometry>>& samples) {
    const auto count = std::ssize(samples);
    constexpr int holes = Geometry::board_size;
    const auto cpu_float = at::TensorOptions().device(at::kCPU).dtype(at::kFloat);
    TrainingBatch batch;
    batch.features = at::empty({count, 2 * holes}, cpu_float);
    batch.policy = at::empty({count, holes}, cpu_float);
    batch.value = at::empty({count, 1}, cpu_float);
    batch.rows.reserve(samples.size());
    auto features = batch.features.accessor<float, 2>();
    auto policies = batch.policy.accessor<float, 2>();
    auto values = batch.value.accessor<float, 2>();
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& [game, sample] = samples[i];
        encode_stone_planes<Geometry>(features[i], sample.own, sample.opponent);
        std::copy(sample.policy.begin(), sample.policy.end(), policies[i].data());
        values[i][0] = sample.value.value();
        batch.rows.push_back({game, sample.ply});
    }
    batch.legal = legal_move_mask(batch.features);
    return batch;
}
} // namespace

template<class Geometry>
void for_each_batch(const training::DatasetSplit<Geometry>& data, training::Partition partition,
                    BatchOptions options, const std::function<void(const TrainingBatch&)>& consume) {
    if (!options.batch_size) throw std::invalid_argument("Batch size must be positive");
    const bool train = partition == training::Partition::train;
    const bool shuffle = train && options.shuffle_buffer > 0;
    const bool augment = train ? options.augment_training : options.augment_evaluation;
    std::mt19937 order_rng(options.seed);
    std::mt19937 augmentation_rng(options.seed);

    std::vector<std::size_t> games;
    for (std::size_t i = 0; i < data.games().size(); ++i) {
        if (data.games()[i].partition == partition) games.push_back(i);
    }
    if (shuffle) std::shuffle(games.begin(), games.end(), order_rng);

    std::vector<IndexedSample<Geometry>> batch, window;
    const auto add_to_batch = [&](IndexedSample<Geometry>&& row) {
        if (augment) row.sample = training::augment_sample(row.sample, augmentation_rng);
        batch.push_back(std::move(row));
        if (batch.size() == options.batch_size) {
            consume(encode_batch(batch));
            batch.clear();
        }
    };
    const auto flush_window = [&] {
        std::shuffle(window.begin(), window.end(), order_rng);
        for (auto& row : window) add_to_batch(std::move(row));
        window.clear();
    };

    for (auto id : games) {
        auto game = data.load_game(id);
        for (auto& sample : game.samples) {
            IndexedSample<Geometry> row{id, std::move(sample)};
            if (shuffle) {
                window.push_back(std::move(row));
                if (window.size() == options.shuffle_buffer) flush_window();
            } else {
                add_to_batch(std::move(row));
            }
        }
    }
    if (!window.empty()) flush_window();
    if (!batch.empty()) consume(encode_batch(batch));
}

template<class Geometry>
using VisitBatches = void(const training::DatasetSplit<Geometry>&, training::Partition, BatchOptions,
                          const std::function<void(const TrainingBatch&)>&);
template VisitBatches<HexGeometry<1>> for_each_batch<HexGeometry<1>>;
template VisitBatches<HexGeometry<2>> for_each_batch<HexGeometry<2>>;
template VisitBatches<HexGeometry<3>> for_each_batch<HexGeometry<3>>;
template VisitBatches<HexGeometry<4>> for_each_batch<HexGeometry<4>>;

} // namespace pretahovana::neural
