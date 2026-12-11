#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace pretahovana::benchmark {

struct Options {
    std::optional<std::filesystem::path> model;
    std::string device = "auto";
    std::uint32_t batch_size = 1;
    std::uint32_t warmup = 10;
    std::uint32_t repetitions = 100;
    std::uint32_t seed = 42;
};

Options parse_options(int argc, char* argv[]);

} // namespace pretahovana::benchmark
