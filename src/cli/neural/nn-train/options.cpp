#include <cli/neural/nn-train/options.hpp>

#include <charconv>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string_view>

namespace pretahovana::cli {
namespace {

template<class T>
T number(std::string_view flag, std::string_view text, T minimum) {
    T value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end || !std::isfinite(value) || value < minimum) {
        throw std::invalid_argument("Invalid number for " + std::string(flag));
    }
    return value;
}

} // namespace

TrainOptions parse_train_options(int argc, char* argv[]) {
    TrainOptions options;
    auto& config = options.config;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (!seen.insert(flag).second && flag != "--dataset") throw std::invalid_argument("Duplicate " + std::string(flag));
        if (flag == "--resume") {
            options.resume = true;
            continue;
        }
        if (++i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Missing value for " + std::string(flag));
        }
        const std::string_view value = argv[i];
        if (flag == "--dataset") options.datasets.emplace_back(value);
        else if (flag == "--output") options.output = value;
        else if (flag == "--warm-start") options.warm_start = value;
        else if (flag == "--device") options.device = value;
        else if (flag == "--epochs") options.epochs = number(flag, value, 1u);
        else if (flag == "--batch-size") config.batch_size = number(flag, value, 1u);
        else if (flag == "--seed") config.seed = number(flag, value, 0u);
        else if (flag == "--hidden-width") config.hidden_width = number(flag, value, 1);
        else if (flag == "--hidden-depth") config.hidden_depth = number(flag, value, 1);
        else if (flag == "--learning-rate") config.learning_rate = number(flag, value, 0.0);
        else if (flag == "--weight-decay") config.weight_decay = number(flag, value, 0.0);
        else if (flag == "--validation-percent") options.validation_percent = number(flag, value, 1u);
        else if (flag == "--test-percent") options.test_percent = number(flag, value, 0u);
        else throw std::invalid_argument("Unknown option " + std::string(flag));
    }
    options.width_given = seen.contains("--hidden-width");
    options.depth_given = seen.contains("--hidden-depth");
    if (options.output.empty()) throw std::invalid_argument("--output DIR is required");
    if (options.resume) {
        for (const auto flag : seen) {
            if (flag != "--resume" && flag != "--output" && flag != "--epochs" && flag != "--device") {
                throw std::invalid_argument("Resume restores " + std::string(flag) + " from the checkpoint");
            }
        }
    } else if (options.datasets.empty()) {
        throw std::invalid_argument("Supply at least one --dataset DIR");
    }
    return options;
}

} // namespace pretahovana::cli
