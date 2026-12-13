#include <cli/remote/train/report.hpp>
#include <protocol/json/game.hpp>

namespace pretahovana::train {

void Report::Stats::record(const protocol::Game& game, const http::SubmissionTiming& submissions) {
    switch (game.status) {
    case protocol::GameStatus::won:
        ++won;
        break;
    case protocol::GameStatus::lost:
        ++lost;
        break;
    case protocol::GameStatus::lost_on_time:
        ++lost_on_time;
        break;
    case protocol::GameStatus::playing:
        throw std::logic_error("Training game is still playing");
    }
    if (game.status != protocol::GameStatus::lost_on_time)
        stones += game.stones.you;
    timing.count += submissions.count;
    timing.total += submissions.total;
}

nlohmann::json Report::Stats::json() const {
    const int games = won + lost + lost_on_time;
    nlohmann::json result{{"games", games},
                          {"won", won},
                          {"lost", lost},
                          {"lost_on_time", lost_on_time},
                          {"mean_stones", nullptr},
                          {"submissions", timing.count},
                          {"avg_move_latency_ms", nullptr}};
    if (games)
        result["mean_stones"] = static_cast<double>(stones) / games;
    if (timing.count) {
        const std::chrono::duration<double, std::milli> elapsed = timing.total;
        result["avg_move_latency_ms"] = elapsed.count() / timing.count;
    }
    return result;
}

void Report::record(const protocol::Game& game, const http::SubmissionTiming& timing) {
    overall_.record(game, timing);
    by_level_and_side_[{game.level, game.you_are}].record(game, timing);
}

nlohmann::json Report::json() const {
    auto result = overall_.json();
    auto levels = nlohmann::json::array();
    for (const auto& [key, stats] : by_level_and_side_) {
        const auto [level, side] = key;
        auto row = stats.json();
        row["level"] = level;
        row["you_are"] = side;
        levels.push_back(std::move(row));
    }
    result["levels"] = std::move(levels);
    return result;
}

} // namespace pretahovana::train
