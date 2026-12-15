#pragma once

#include <cstdint>

namespace pretahovana {

// How an alpha-beta score relates to the position's minimax value.
enum class ScoreBound : std::uint8_t { exact, lower, upper };

} // namespace pretahovana
