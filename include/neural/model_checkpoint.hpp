#pragma once

#include <neural/policy_value_network.hpp>

#include <filesystem>
#include <memory>
#include <string>

namespace pretahovana::neural {

// A restored CPU network and the identity used by the policy/value predictor.
struct ModelCheckpoint {
    std::string model_id;
    std::unique_ptr<PolicyValueNetworkImpl> network;
};

// Atomically publish the model. Finish any training update before calling.
void save_model_checkpoint(const std::filesystem::path& path, const PolicyValueNetworkImpl& network,
                           const std::string& model_id);

// Check the format, feature encoding, board size, and weights before returning the restored model.
ModelCheckpoint load_model_checkpoint(const std::filesystem::path& path,
                                      int expected_holes = CompetitionGeometry::board_size);

} // namespace pretahovana::neural
