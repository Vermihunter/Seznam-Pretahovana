#pragma once

#include <neural/model/policy_value_network.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace pretahovana::neural {

// A restored CPU network and the identity used by the policy/value predictor.
struct ModelCheckpoint {
    std::string model_id;
    std::unique_ptr<PolicyValueNetworkImpl> network;
    std::uint32_t payload_crc32{};
};

// Atomically publish the model. Finish any training update before calling.
void save_model_checkpoint(const std::filesystem::path& path, const PolicyValueNetworkImpl& network,
                           const std::string& model_id);

// Check the format, encoding and weights. Pass nullopt to accept the checkpoint's own board size.
ModelCheckpoint load_model_checkpoint(const std::filesystem::path& path,
                                      std::optional<int> expected_holes = CompetitionGeometry::board_size);

} // namespace pretahovana::neural
