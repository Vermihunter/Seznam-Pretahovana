#include <cli/neural/nn-benchmark/options.hpp>

#include <charconv>
#include <stdexcept>
#include <string_view>

namespace pretahovana::benchmark {
namespace {

std::uint32_t number(std::string_view flag, std::string_view text) {
    std::uint32_t value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end) throw std::invalid_argument("Invalid number for " + std::string(flag));
    return value;
}

} // namespace

Options parse_options(int argc, char* argv[]) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (++i == argc) throw std::invalid_argument("Missing value for " + std::string(flag));
        const std::string_view value = argv[i];
        if (flag == "--model") options.model = value;
        else if (flag == "--device") options.device = value;
        else if (flag == "--batch-size") options.batch_size = number(flag, value);
        else if (flag == "--warmup") options.warmup = number(flag, value);
        else if (flag == "--repetitions") options.repetitions = number(flag, value);
        else if (flag == "--seed") options.seed = number(flag, value);
        else throw std::invalid_argument("Unknown option " + std::string(flag));
    }
    if (!options.batch_size || !options.repetitions) {
        throw std::invalid_argument("--batch-size and --repetitions must be positive");
    }
    return options;
}

} // namespace pretahovana::benchmark
