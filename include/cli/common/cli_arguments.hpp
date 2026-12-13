#pragma once

#include <cli/common/number_option.hpp>

#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::cli {

// Read the unsigned counts and seeds used by offline commands and benchmarks.
inline std::uint32_t unsigned_number(std::string_view option, std::string_view text) {
    return option_number<std::uint32_t>(option, text);
}

// Consume the next argument, rejecting an empty value or another option.
inline std::string_view option_value(int argc, char** argv, int& index, std::string_view key) {
    ++index;
    if (index == argc || !*argv[index] || std::string_view(argv[index]).starts_with("--")) {
        throw std::invalid_argument("Missing value for " + std::string(key));
    }

    return argv[index];
}

// Both offline executables take one value per option.
template <class ParseOption>
void read_options(int argc, char** argv, ParseOption parse) {
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second) {
            throw std::invalid_argument("Duplicate option: " + std::string(key));
        }

        parse(key, option_value(argc, argv, i, key));
    }
}

} // namespace pretahovana::cli
