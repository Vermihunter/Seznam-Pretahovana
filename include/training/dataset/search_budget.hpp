#pragma once

#include <cstdint>
#include <optional>

namespace pretahovana::training {

// Per-move limits used to produce the targets. An absent limit was unrestricted.
struct SearchBudget {
    std::optional<std::uint64_t> simulations{};
    std::optional<std::uint64_t> nodes{};
    std::optional<unsigned> depth{};
    std::optional<std::uint64_t> move_time_ms{};
    bool operator==(const SearchBudget&) const = default;
};

} // namespace pretahovana::training
