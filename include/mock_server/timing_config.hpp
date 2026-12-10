#pragma once

#include <mock_server/move_timing.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace pretahovana::mock_server {

MoveTiming load_move_timing(const std::string& env_file,
                          std::optional<std::chrono::milliseconds> limit,
                          std::optional<std::chrono::milliseconds> grace);
std::chrono::milliseconds parse_milliseconds(std::string_view value, std::string_view setting);

} // namespace pretahovana::mock_server
