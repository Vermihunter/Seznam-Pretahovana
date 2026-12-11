#pragma once

#include <core/policy_value_predictor.hpp>
#include <neural/board_encoding.hpp>
#include <neural/legal_move_mask.hpp>
#include <neural/model_checkpoint.hpp>
#include <neural/policy_value_network.hpp>

#include <c10/core/InferenceMode.h>

#include <algorithm>
#include <memory>

namespace pretahovana::neural {

// Owns one frozen network for offline policy/value inference on the selected device.
template<class Geometry = CompetitionGeometry>
class TorchPolicyValuePredictor final : public PolicyValuePredictor<Geometry> {
public:
    // Transfer the loaded network to this predictor before its first prediction.
    TorchPolicyValuePredictor(std::unique_ptr<PolicyValueNetworkImpl> network, c10::Device device,
                              std::string model_id)
        : PolicyValuePredictor<Geometry>(std::move(model_id)), network_(std::move(network)), device_(device) {
        if (!network_) throw std::invalid_argument("A policy/value predictor needs a network");
        network_->to(device_);
        network_->eval();
    }

private:
    PolicyValuePrediction<Geometry> predict_nonterminal(const MctsPosition<Geometry>& position) const override {
        c10::InferenceMode inference;
        const at::Tensor features = encode_board(position).to(device_);
        const auto [logits, value] = network_->forward(features);
        if (logits.sizes() != at::IntArrayRef{Geometry::board_size} || value.sizes() != at::IntArrayRef{1}) {
            throw std::runtime_error("Expected one policy logit per hole and one position value");
        }
        if (!logits.is_floating_point() || !logits.isfinite().all().item<bool>()) {
            throw std::runtime_error("Policy logits must be finite floating-point scores");
        }

        PolicyValuePrediction<Geometry> result;
        if (!value.is_floating_point()) throw std::runtime_error("Expected a floating-point position value");
        result.value = value.item<double>();
        if (!is_valid_mcts_reward(result.value)) {
            throw std::runtime_error("Position value must be finite and in [-1, 1]");
        }
        const auto priors = masked_softmax(logits, legal_move_mask(features));
        const at::Tensor cpu_priors = priors.to(at::kCPU, at::kDouble).contiguous();
        std::copy_n(cpu_priors.const_data_ptr<double>(), result.priors.size(), result.priors.begin());
        return result;
    }

    std::unique_ptr<PolicyValueNetworkImpl> network_;
    c10::Device device_;
};

// Load a frozen predictor for this board geometry before starting a game.
template<class Geometry = CompetitionGeometry>
auto load_policy_value_predictor(const std::filesystem::path& path, c10::Device device) {
    auto checkpoint = load_model_checkpoint(path, Geometry::board_size);
    return std::make_unique<TorchPolicyValuePredictor<Geometry>>(std::move(checkpoint.network), device,
                                                               std::move(checkpoint.model_id));
}

} // namespace pretahovana::neural
