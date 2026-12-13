#include <http/competition/match_checkpoint.hpp>

#include <fstream>
#include <stdexcept>

namespace pretahovana::http {
namespace fs = std::filesystem;

protocol::Match create_saved_match(Client& client, const fs::path& checkpoint) {
    // Reserve the destination before consuming a match allowance. Two creators
    // using the same checkpoint cannot both reach the server.
    auto pending = checkpoint;
    pending += ".pending";
    if (!fs::create_directory(pending)) {
        throw std::runtime_error("Match creation already pending at " + pending.string());
    }
    const fs::path staged = pending / "match.json";
    protocol::Match match{};
    bool creation_started = false;
    try {
        if (fs::exists(checkpoint))
            throw std::runtime_error("Match checkpoint already exists");
        std::ofstream output;
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.open(staged);
        creation_started = true;
        try {
            match = client.create_match();
        } catch (const HttpError& error) {
            // Authentication and quota rejections are definitive. A lost reply is not.
            if (error.status == 401 || error.status == 403 || error.status == 409)
                creation_started = false;
            throw;
        }
        output << nlohmann::json{{"match_id", match.id}} << '\n';
        output.close();
        fs::rename(staged, checkpoint);
    } catch (...) {
        std::error_code ignored;
        if (!creation_started) {
            fs::remove(staged, ignored);
            fs::remove(pending, ignored);
            throw;
        }
        if (match.id.empty()) {
            std::throw_with_nested(std::runtime_error(
                "Match creation outcome unknown; checkpoint pending at " + pending.string()));
        }
        // Preserve the staged file and identify the already-created match.
        std::throw_with_nested(
            std::runtime_error("Could not save match " + match.id + " to " + checkpoint.string()));
    }
    std::error_code ignored;
    fs::remove(pending, ignored);
    return match;
}

MatchResult resume_saved_match(const ClientConfig& config, const fs::path& checkpoint,
                               PlayerFactory make_player) {
    std::ifstream input(checkpoint);
    if (!input)
        throw std::runtime_error("Cannot open match checkpoint: " + checkpoint.string());
    const auto saved = nlohmann::json::parse(input);
    const auto id = saved.at("match_id").get<std::string>();
    return run_remote_match(config, id, std::move(make_player));
}

} // namespace pretahovana::http
