#include <http/competition/game_log.hpp>

#include <chrono>
#include <stdexcept>

namespace pretahovana::http {

GameLog::GameLog(const std::filesystem::path& directory, const std::string& game_id)
    : game_id_(game_id) {
    if (game_id.empty() ||
        game_id.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~") !=
            std::string::npos) {
        throw std::invalid_argument("Invalid game ID for log filename");
    }
    std::filesystem::create_directories(directory);
    const auto path = directory / ("game-" + game_id + ".jsonl");
    output_.open(path, std::ios::app);
    if (!output_)
        throw std::runtime_error("Cannot open game log: " + path.string());
    output_.exceptions(std::ios::badbit | std::ios::failbit);
}

void GameLog::write(const char* event, nlohmann::json fields) {
    using namespace std::chrono;
    fields["event"] = event;
    fields["game_id"] = game_id_;
    fields["timestamp_ms"] =
        duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    output_ << fields.dump() + '\n' << std::flush;
}

} // namespace pretahovana::http
