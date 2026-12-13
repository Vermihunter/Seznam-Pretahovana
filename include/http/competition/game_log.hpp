#pragma once

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace pretahovana::http {

// One append-only JSON Lines stream per server game ID.
class GameLog {
public:
    GameLog(const std::filesystem::path& directory, const std::string& game_id);
    void write(const char* event, nlohmann::json fields);

private:
    std::string game_id_;
    std::ofstream output_;
};

} // namespace pretahovana::http
