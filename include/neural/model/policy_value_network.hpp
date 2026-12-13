#pragma once

#include <neural/model/policy_value_options.hpp>
#include <neural/model/policy_value_output.hpp>

#include <torch/nn/module.h>
#include <torch/nn/modules/container/sequential.h>
#include <torch/nn/modules/linear.h>
#include <torch/nn/pimpl.h>

namespace pretahovana::neural {

// A shared multilayer perceptron with separate policy and value heads.
class PolicyValueNetworkImpl : public torch::nn::Module {
public:
    explicit PolicyValueNetworkImpl(PolicyValueOptions options = {});

    // Architecture used to construct the registered layers.
    PolicyValueOptions options() const {
        return options_;
    }

    // Predict raw move scores and a value in [-1, 1] for one encoded board or a batch.
    PolicyValueOutput forward(const at::Tensor& features);

private:
    PolicyValueOptions options_;
    torch::nn::Sequential trunk{nullptr};
    torch::nn::Linear policy_head{nullptr};
    torch::nn::Linear value_head{nullptr};
};

TORCH_MODULE(PolicyValueNetwork);

} // namespace pretahovana::neural
