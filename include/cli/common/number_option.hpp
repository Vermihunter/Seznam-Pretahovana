#pragma once

#include <charconv>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace pretahovana::cli {

// Parse the whole argument and apply the option's inclusive lower bound.
template <class Number>
Number option_number(std::string_view flag, std::string_view text,
                     Number minimum = std::numeric_limits<Number>::lowest()) {
    Number value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);

    // Reject partial conversions such as "42ms" as well as range errors.
    if (error != std::errc{} || pos != end || value < minimum) {
        throw std::invalid_argument("Invalid number for " + std::string(flag));
    }

    return value;
}

} // namespace pretahovana::cli
