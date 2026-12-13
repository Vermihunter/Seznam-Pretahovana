#include <cli/common/command_output.hpp>
#include <cli/runners.hpp>
#include <neural/inference/device.hpp>

#include <ATen/ops/ones.h>
#include <torch/version.h>

#include <exception>
#include <iostream>
#include <string_view>

// Run the neural-check command and report its exit status.
int pretahovana::apps::run_neural_check(int argc, char** argv) {
    std::string_view mode = "auto";
    if (argc == 3 && std::string_view(argv[1]) == "--device") {
        mode = argv[2];
    } else if (argc != 1) {
        std::cerr << "Usage: neural-check [--device auto|cpu|cuda]\n";
        return 1;
    }

    try {
        const auto device = pretahovana::neural::select_device(mode);
        const auto tensor = at::ones({1}, device);
        if (tensor.item<float>() != 1.0f) {
            std::cerr << "LibTorch tensor check failed on " << device << '\n';
            return 1;
        }
        std::cout << "LibTorch " << TORCH_VERSION << " tensor check passed on " << tensor.device()
                  << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
