#include <ATen/ops/ones.h>
#include <torch/version.h>

#include <iostream>

int main() {
    const auto tensor = at::ones({1}, at::kCPU);
    if (tensor.item<float>() != 1.0f) {
        std::cerr << "LibTorch CPU tensor check failed\n";
        return 1;
    }

    std::cout << "LibTorch " << TORCH_VERSION << " CPU tensor check passed\n";
}
