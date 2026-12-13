#include <cli/common/command_output.hpp>
#include <cli/neural/nn-benchmark/options.hpp>
#include <cli/runners.hpp>
#include <neural/inference/device.hpp>
#include <neural/model/model_checkpoint.hpp>

#include <ATen/Context.h>
#include <ATen/ops/cat.h>
#include <ATen/ops/randint.h>
#include <c10/core/InferenceMode.h>
#include <nlohmann/json.hpp>
#include <torch/cuda.h>
#include <torch/version.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <string_view>
#include <vector>

namespace pretahovana::benchmark {
namespace {
using namespace neural;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

// Generate empty, own, or opponent occupancy on CPU so each device sees the same batch.
at::Tensor make_batch(const Options& options, int holes, c10::Device device) {
    at::manual_seed(options.seed);
    const auto cells =
        at::randint(3, {options.batch_size, holes}, at::TensorOptions().device(at::kCPU));
    return at::cat({cells.eq(1), cells.eq(2)}, 1).to(device, at::kFloat);
}

nlohmann::json run(const Options& options) {
    const auto device = select_device(options.device);
    at::manual_seed(options.seed);
    auto model = options.model ? load_model_checkpoint(*options.model, std::nullopt)
                               : ModelCheckpoint{"untrained-default",
                                                 std::make_unique<PolicyValueNetworkImpl>()};
    model.network->to(device);
    model.network->eval();
    c10::InferenceMode inference;
    const auto architecture = model.network->options();
    const auto features = make_batch(options, architecture.holes, device);
    const auto synchronize = [&] {
        if (features.is_cuda())
            torch::cuda::synchronize(features.device().index());
    };

    std::vector<double> samples;
    samples.reserve(options.repetitions);
    for (std::uint32_t i = 0; i < options.warmup; ++i)
        model.network->forward(features);
    synchronize();
    for (std::uint32_t i = 0; i < options.repetitions; ++i) {
        const auto start = Clock::now();
        model.network->forward(features);
        synchronize();
        samples.push_back(Milliseconds(Clock::now() - start).count());
    }

    const double mean_ms = std::accumulate(samples.begin(), samples.end(), 0.0) / samples.size();
    std::sort(samples.begin(), samples.end());
    const auto percentile = [&](std::size_t percent) {
        return samples[(samples.size() * percent + 99) / 100 - 1];
    };
    return {{"model_id", model.model_id},
            {"device", features.device().str()},
            {"seed", options.seed},
            {"architecture",
             {{"holes", architecture.holes},
              {"hidden_width", architecture.hidden_width},
              {"hidden_depth", architecture.hidden_depth}}},
            {"build",
             {{"configuration", BENCH_BUILD_TYPE},
              {"compiler", BENCH_COMPILER},
              {"libtorch", TORCH_VERSION}}},
            {"batch_size", options.batch_size},
            {"warmup", options.warmup},
            {"repetitions", options.repetitions},
            {"latency_ms",
             {{"mean", mean_ms},
              {"p50", percentile(50)},
              {"p95", percentile(95)},
              {"p99", percentile(99)},
              {"max", samples.back()}}},
            {"positions_per_second", options.batch_size * 1000.0 / mean_ms}};
}
} // namespace
} // namespace pretahovana::benchmark

// Run the nn-benchmark command and report its exit status.
int pretahovana::apps::run_nn_benchmark(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << "Usage: nn-benchmark [--model FILE] [--device auto|cpu|cuda] [--batch-size N] "
                     "[--warmup N] [--repetitions N] [--seed N]\n";
        return 0;
    }
    try {
        using namespace pretahovana::benchmark;
        std::cout << run(parse_options(argc, argv)).dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
