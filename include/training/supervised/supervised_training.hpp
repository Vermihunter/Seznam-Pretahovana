#pragma once

#include <neural/model/policy_value_network.hpp>
#include <training/supervised/policy_value_loss.hpp>
#include <training/supervised/training_batch.hpp>

#include <torch/optim/adamw.h>

namespace pretahovana::neural {

struct SupervisedOptions {
    std::size_t epochs = 1;
    double learning_rate = 0.001;
    double weight_decay = 0.01; // AdamW decoupled weight decay.
    c10::Device device = c10::kCPU;
    BatchOptions batches; // Base seed for shuffling and augmentation.
    LossWeights loss;
};

// Means over individual positions, including the final partial batch.
struct SplitMetrics {
    std::size_t samples = 0;
    std::size_t batches = 0;
    double policy_loss = 0;
    double value_loss = 0;
    double total_loss = 0;
    double policy_accuracy = 0; // Fraction choosing a highest-probability teacher move.
    double stone_mae = 0;       // Mean absolute error in the predicted final stone margin.
};

struct EpochMetrics {
    SplitMetrics training;
    SplitMetrics validation;
};

struct SupervisedReport {
    std::vector<EpochMetrics> epochs;
    std::size_t best_epoch = 0; // One-based epoch with the lowest validation total loss.
};

// Move the network to the training device before binding AdamW to its parameters.
torch::optim::AdamW make_supervised_optimizer(PolicyValueNetworkImpl& model,
                                              const SupervisedOptions& options);

// Run a training and validation pass. The zero-based epoch determines the shuffle and augmentation seed.
template <class Geometry>
EpochMetrics train_supervised_epoch(PolicyValueNetworkImpl& model,
                                    const training::DatasetSplit<Geometry>& data,
                                    const SupervisedOptions& options,
                                    torch::optim::AdamW& optimizer, std::size_t epoch_index);

// Fit the supplied network and save the best validation weights with ID "<model_id>/epoch-N".
// On return the network holds the final epoch's weights in evaluation mode on options.device.
template <class Geometry>
SupervisedReport
train_supervised(PolicyValueNetworkImpl& model, const training::DatasetSplit<Geometry>& data,
                 const SupervisedOptions& options, const std::filesystem::path& best_model,
                 const std::string& model_id);

} // namespace pretahovana::neural
