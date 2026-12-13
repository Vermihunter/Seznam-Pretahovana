#pragma once

#include <http/competition/submission_timing.hpp>
#include <protocol/game.hpp>

#include <nlohmann/json.hpp>

#include <map>
#include <utility>

namespace pretahovana::train {

// Accumulates completed games from one training invocation.
class Report {
public:
    void record(const protocol::Game& game, const http::SubmissionTiming& timing);
    nlohmann::json json() const;

private:
    struct Stats {
        int won{}, lost{}, lost_on_time{};
        std::int64_t stones{};
        http::SubmissionTiming timing;

        void record(const protocol::Game& game, const http::SubmissionTiming& submissions);
        nlohmann::json json() const;
    };

    Stats overall_;
    std::map<std::pair<int, protocol::Side>, Stats> by_level_and_side_;
};

} // namespace pretahovana::train
