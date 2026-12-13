#include <neural/inference/device.hpp>

#include <torch/cuda.h>

#include <stdexcept>
#include <string>

namespace pretahovana::neural {

c10::Device select_device(std::string_view mode) {
    if (mode == "cpu") {
        return c10::kCPU;
    }
    if (mode != "auto" && mode != "cuda") {
        throw std::invalid_argument("Unknown device '" + std::string(mode) +
                                    "'. Expected cpu, cuda, or auto.");
    }
    if (torch::cuda::is_available()) {
        return c10::kCUDA;
    }
    if (mode == "cuda") {
        throw std::runtime_error(
            "CUDA was requested but is unavailable. Check your LibTorch build, driver, and visible GPUs.");
    }
    return c10::kCPU;
}

} // namespace pretahovana::neural
