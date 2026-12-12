#pragma once

#include <charconv>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::cli {

inline std::uint32_t unsigned_number(std::string_view option, std::string_view text) {
    std::uint32_t value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end) throw std::invalid_argument("Invalid number for " + std::string(option));
    return value;
}

// Both offline executables take one value per option.
template<class ParseOption>
void read_options(int argc, char** argv, ParseOption parse) {
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second) throw std::invalid_argument("Duplicate option: " + std::string(key));
        if (++i == argc || std::string_view(argv[i]).starts_with("--") || !*argv[i])
            throw std::invalid_argument("Missing value for " + std::string(key));
        parse(key, std::string_view(argv[i]));
    }
}

} // namespace pretahovana::cli
