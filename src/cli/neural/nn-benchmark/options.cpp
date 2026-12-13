#include <cli/neural/nn-benchmark/options.hpp>

#include <cli/common/cli_arguments.hpp>
#include <stdexcept>
#include <string_view>

namespace pretahovana::benchmark {

// Parse and validate the options for this command.
Options parse_options(int argc, char* argv[]) {
    Options options;

    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (++i == argc) {
            throw std::invalid_argument("Missing value for " + std::string(flag));
        }
        const std::string_view value = argv[i];
        if (flag == "--model") {
            options.model = value;
        } else if (flag == "--device") {
            options.device = value;
        } else if (flag == "--batch-size") {
            options.batch_size = cli::unsigned_number(flag, value);
        } else if (flag == "--warmup") {
            options.warmup = cli::unsigned_number(flag, value);
        } else if (flag == "--repetitions") {
            options.repetitions = cli::unsigned_number(flag, value);
        } else if (flag == "--seed") {
            options.seed = cli::unsigned_number(flag, value);
        } else {
            throw std::invalid_argument("Unknown option " + std::string(flag));
        }
    }
    if (!options.batch_size || !options.repetitions) {
        throw std::invalid_argument("--batch-size and --repetitions must be positive");
    }
    return options;
}

} // namespace pretahovana::benchmark
