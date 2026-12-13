#pragma once

#include <training/dataset/dataset_split.hpp>

#include <ATen/core/Tensor.h>

#include <functional>

namespace pretahovana::neural {

struct BatchOptions {
    std::size_t batch_size = 64;
    std::size_t shuffle_buffer = 1024; // Training rows per shuffle window. Zero keeps source order.
    std::uint32_t seed = 42; // Use a different seed per epoch to vary order and orientations.
    bool augment_training = true;
    bool augment_evaluation = false;
};

struct BatchRow {
    std::size_t game_index; // Index into DatasetSplit::games(), including the source and teacher.
    std::uint8_t ply;
};

struct TrainingBatch {
    at::Tensor features; // CPU float32 [B, 2H], mover then opponent.
    at::Tensor legal;    // CPU bool [B, H].
    at::Tensor policy;   // CPU float32 [B, H], indexed by hole.
    at::Tensor value;    // CPU float32 [B, 1], final normalized mover margin.
    std::vector<BatchRow> rows;
};

// Encode replay positions without dataset-split row indices.
TrainingBatch encode_replay_batch(const std::vector<training::TrainingSample<>>& samples);

// Stream one partition for one epoch. Emit the final partial batch, and no batches for an empty split.
template <class Geometry>
void for_each_batch(const training::DatasetSplit<Geometry>& data, training::Partition partition,
                    BatchOptions options, const std::function<void(const TrainingBatch&)>& consume);

} // namespace pretahovana::neural
