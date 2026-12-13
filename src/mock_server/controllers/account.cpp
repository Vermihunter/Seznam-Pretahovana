#include <mock_server/controllers/games_controller.hpp>
#include <mock_server/controllers/responses.hpp>

#include <nlohmann/json.hpp>

namespace pretahovana::mock_server {
namespace {

nlohmann::json level_result(int level, Side side, const LevelStatistics& stats) {
    nlohmann::json result = {
        {"level", level},           {"you_are", side == Side::first ? "first" : "second"},
        {"games", stats.games},     {"won", stats.won},
        {"lost", stats.lost},       {"lost_on_time", stats.lost_on_time},
        {"playing", stats.playing}, {"your_moves", stats.your_moves},
        {"avg_stones", nullptr},    {"avg_ms", nullptr},
        {"max_ms", nullptr}};
    const unsigned finished = stats.games - stats.playing;
    if (finished > 0) {
        result["avg_stones"] = static_cast<double>(stats.total_stones) / finished;
    }
    if (stats.timed_moves > 0) {
        result["avg_ms"] = stats.total_ms / stats.timed_moves;
        result["max_ms"] = stats.max_ms;
    }
    return result;
}

} // namespace

void GamesController::me(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    const auto stats = store_->training_statistics();
    auto levels = nlohmann::json::array();
    for (const auto& [group, results] : stats.levels) {
        const auto [level, side] = group;
        levels.push_back(level_result(level, side, results));
    }

    reply(json_response(drogon::k200OK, {{"name", "local"},
                                         {"games", stats.games},
                                         {"max_games", stats.max_games},
                                         {"matches", matches_->count()},
                                         {"max_matches", matches_->allowance()},
                                         {"levels", std::move(levels)}}));
}

} // namespace pretahovana::mock_server
