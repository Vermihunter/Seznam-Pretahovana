#pragma once

#include <mock_server/server.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace pretahovana::mock_server {

struct ServerOverrides {
    std::optional<std::string_view> move_limit;
    std::optional<std::string_view> move_grace;
    std::optional<std::string_view> max_games;
};

void load_server_config(Options& options, const std::string& env_file,
                        const ServerOverrides& overrides);

} // namespace pretahovana::mock_server
