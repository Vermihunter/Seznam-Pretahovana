#include <core/board/board.hpp>
#include <training/reinforcement/promotion.hpp>

#include <cmath>
#include <set>

namespace pretahovana::neural {
namespace {
using Json = nlohmann::json;

int stones(const Json& value) {
    if (!value.is_number_integer() || value < 0 || value > CompetitionGeometry::board_size)
        throw std::invalid_argument("Invalid awarded stone count");
    return value.get<int>();
}
} // namespace

void PromotionPolicy::validate() const {
    if (!minimum_pairs || !std::isfinite(minimum_mean_margin) || minimum_mean_margin <= 0)
        throw std::invalid_argument("Promotion requires positive pair and stone-margin thresholds");
}

PromotionDecision assess_promotion(const Json& tournament, const PromotionPolicy& policy) {
    policy.validate();
    if (tournament.at("format") != "pretahovana-candidate-evaluation-v1")
        throw std::invalid_argument("Unknown candidate tournament format");

    const auto& openings = tournament.at("openings");
    if (!openings.is_array() || openings.empty() ||
        tournament.at("settings").at("pairs") != openings.size())
        throw std::invalid_argument("Incomplete tournament opening list");
    std::set<std::uint64_t> groups;
    for (const auto& opening : openings) {
        const auto& group = opening.at("opening_group");
        if (!group.is_number_integer() ||
            (!group.is_number_unsigned() && group.get<std::int64_t>() < 0) ||
            !groups.insert(group.get<std::uint64_t>()).second)
            throw std::invalid_argument("Invalid or duplicate tournament opening");
    }

    double champion_margin = 0;
    for (const std::string_view name : {"champion", "mcts", "alpha-beta-vulnerability"}) {
        const auto& match = tournament.at("matches").at(name);
        const auto& pairs = match.at("pairs");
        if (!pairs.is_array() || pairs.size() != openings.size() ||
            match.at("games") != 2 * pairs.size())
            throw std::invalid_argument("Incomplete candidate match");
        for (std::size_t i = 0; i < pairs.size(); ++i) {
            const auto& pair = pairs[i];
            if (pair.at("opening_group") != openings[i].at("opening_group"))
                throw std::invalid_argument("Candidate match used a different opening");
            const auto margin =
                (stones(pair.at("candidate_first")) - stones(pair.at("opponent_second")) +
                 stones(pair.at("candidate_second")) - stones(pair.at("opponent_first"))) /
                2.0;
            if (name == "champion")
                champion_margin += margin;
        }
    }

    const auto mean = champion_margin / openings.size();
    using Outcome = PromotionDecision::Outcome;
    auto outcome = Outcome::inconclusive;
    if (openings.size() >= policy.minimum_pairs) {
        if (mean >= policy.minimum_mean_margin)
            outcome = Outcome::accepted;
        else if (mean <= 0)
            outcome = Outcome::rejected;
    }
    return {outcome, openings.size(), mean};
}

} // namespace pretahovana::neural
