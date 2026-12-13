#include <neural/model/policy_value_network.hpp>

#include <torch/nn/modules/activation.h>

#include <cstdint>
#include <stdexcept>

namespace pretahovana::neural {

PolicyValueNetworkImpl::PolicyValueNetworkImpl(PolicyValueOptions options) : options_(options) {
    if (options.holes < 1 || options.hidden_width < 1 || options.hidden_depth < 1) {
        throw std::invalid_argument(
            "Hole count, hidden width, and hidden depth must all be positive");
    }

    trunk = register_module("trunk", torch::nn::Sequential());
    std::int64_t inputs = 2LL * options.holes;
    for (int layer = 0; layer < options.hidden_depth; ++layer) {
        trunk->push_back(torch::nn::Linear(inputs, options.hidden_width));
        trunk->push_back(torch::nn::ReLU());
        inputs = options.hidden_width;
    }
    policy_head = register_module("policy", torch::nn::Linear(options.hidden_width, options.holes));
    value_head = register_module("value", torch::nn::Linear(options.hidden_width, 1));
}

PolicyValueOutput PolicyValueNetworkImpl::forward(const at::Tensor& features) {
    const auto hidden = trunk->forward(features);
    return {policy_head->forward(hidden), value_head->forward(hidden).tanh()};
}

} // namespace pretahovana::neural
