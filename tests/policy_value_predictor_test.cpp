#include <neural/inference/policy_value_predictor.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

// Count evaluations to distinguish a cancelled request from a discarded result.
class CountingPredictor final : public PolicyValuePredictor<HexGeometry<1>> {
public:
    explicit CountingPredictor(std::string id) : PolicyValuePredictor(std::move(id)) {}
    mutable int evaluations = 0;

private:
    Prediction predict_nonterminal(const Position&) const override {
        ++evaluations;
        return {};
    }
};

TEST(PolicyValuePredictorTest, CancellationBeforeAndAfterEvaluation) {
    CountingPredictor predictor("test-v1");
    const CountingPredictor::Position position{{}, Side::first};
    EXPECT_FALSE(predictor.predict(position, [] { return true; }));
    EXPECT_EQ(predictor.evaluations, 0);
    EXPECT_FALSE(predictor.predict(position, [&] { return predictor.evaluations > 0; }));
    EXPECT_EQ(predictor.evaluations, 1);
}

TEST(PolicyValuePredictorTest, ExposesTheSuppliedModelVersion) {
    EXPECT_THROW(CountingPredictor(""), std::invalid_argument);
    CountingPredictor first("weights-v1");
    CountingPredictor second("weights-v2");
    EXPECT_NE(first.model_id(), second.model_id());
}

} // namespace
} // namespace pretahovana
