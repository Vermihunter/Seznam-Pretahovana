#pragma once

#include <nlohmann/json.hpp>

namespace pretahovana::neural {

struct PromotionPolicy {
    unsigned minimum_pairs = 20;
    double minimum_mean_margin = 1.0; // Candidate stones minus champion stones per game.

    void validate() const;
};

struct PromotionDecision {
    enum class Outcome { accepted, rejected, inconclusive };
    Outcome outcome;
    std::size_t pairs;
    double mean_margin;
};

// Score the two seats of each distinct opening in the champion match.
// A malformed or incomplete tournament throws and leaves the candidate pending.
PromotionDecision assess_promotion(const nlohmann::json& tournament, const PromotionPolicy& policy);

} // namespace pretahovana::neural
