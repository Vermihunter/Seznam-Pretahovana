#pragma once

#include <core/player.hpp>

#include <functional>
#include <memory>

namespace pretahovana {

// Each call creates an independently owned player for the competition board.
using PlayerFactory = std::function<std::unique_ptr<IPlayer<>>()>;

} // namespace pretahovana
