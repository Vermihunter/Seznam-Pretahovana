#pragma once

#include <cli/neural/nn-train/options.hpp>
#include <training/supervised/supervised_training.hpp>

#include <nlohmann/json.hpp>
#include <torch/serialize/archive.h>

namespace pretahovana::cli {

// Metadata and model/optimizer tensors are published together after each completed epoch.
struct TrainState {
    TrainConfig config;
    nlohmann::json split;
    std::string model_id;
    std::string device;
    std::uint32_t target_epochs = 1;
    std::size_t step = 0;
    std::size_t best_epoch = 0;
    std::vector<neural::EpochMetrics> history;
};

nlohmann::json training_summary(const TrainState& state);

struct SavedTraining {
    TrainState state;
    torch::serialize::InputArchive archive;
};

SavedTraining open_training(const std::filesystem::path& path, std::optional<c10::Device> device);

void restore_training(SavedTraining& saved, neural::PolicyValueNetworkImpl& model,
                      torch::optim::AdamW& optimizer, neural::PolicyValueNetworkImpl& best);

void save_training(const std::filesystem::path& path, const TrainState& state,
                   const neural::PolicyValueNetworkImpl& model,
                   const torch::optim::AdamW& optimizer,
                   const neural::PolicyValueNetworkImpl& best);

} // namespace pretahovana::cli
