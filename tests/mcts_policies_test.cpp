#include <players/classical/mcts_player.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Policies = MctsPolicies<Geometry>;

TEST(MctsPoliciesTest, SelectionUsesLegalPriorsByHole) {
    // With two empty holes, the third simulation selects between the two expanded children.
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 5, 0).value();
    MctsPlayer<Geometry> player({.simulation_limit = 3});
    Policies policies;
    int requests = 0;
    policies.action_priors = [&](Policies::Position request) {
        ++requests;
        EXPECT_EQ(request.to_move, Side::first);
        EXPECT_EQ(request.board.legal_moves(), 5u);
        Policies::Priors priors{};
        priors[2] = 1.0;
        return priors;
    };
    policies.score_child = [](auto, const auto&, double, double prior) { return prior; };
    player.set_policies(policies);
    EXPECT_EQ(player.choose_move(board, Side::first, {}).move, Move{2});
    EXPECT_EQ(requests, 1);
    auto distribution = player.root_visit_distribution();
    ASSERT_TRUE(distribution);
    EXPECT_DOUBLE_EQ((*distribution)[2], 2.0 / 3);
    EXPECT_DOUBLE_EQ((*distribution)[0], 1.0 / 3);
    EXPECT_DOUBLE_EQ((*distribution)[1], 0);
    player.set_policies({});
    EXPECT_FALSE(player.root_visit_distribution());
}

TEST(MctsPoliciesTest, RejectsInvalidPriorMass) {
    const auto board = Board<Geometry>::from_stones(1, 0).value();
    Policies::Priors priors{};
    EXPECT_THROW(validate_mcts_priors(board, priors), std::invalid_argument);
    priors[0] = 1; // Occupied.
    EXPECT_THROW(validate_mcts_priors(board, priors), std::invalid_argument);
    priors[0] = 0;
    priors[1] = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(validate_mcts_priors(board, priors), std::invalid_argument);
}

TEST(MctsPoliciesTest, BacksUpLeafValueForThePlayerToMoveAndDiscardsCanceledWork) {
    MctsNodePool<Geometry> tree{{0, Board<Geometry>{}, Side::first}};
    std::mt19937 rng(19);
    Policies policies;
    std::optional<double> reply = 0.75;
    std::vector<Policies::Position> requests;
    policies.leaf_value = [&](Policies::Position position, const Policies::ShouldStop& stop) {
        EXPECT_FALSE(stop());
        requests.push_back(position);
        return reply;
    };
    const auto step = [&] {
        return run_mcts_iteration(tree, 0, 1.0, rng, UniformRandomPolicy{rng}, [] { return false; },
                                  NormalizedStoneMarginReward{}, policies);
    };
    EXPECT_EQ(step(), MctsIterationResult::completed);
    ASSERT_EQ(requests.size(), 1u);
    EXPECT_EQ(requests.front().to_move, Side::second);
    EXPECT_EQ(requests.front().board.occupancy(), tree[1].board.occupancy());
    EXPECT_DOUBLE_EQ(tree.front().mean_value(), -0.75);
    EXPECT_DOUBLE_EQ(tree[1].mean_value(), 0.75);
    reply.reset();
    EXPECT_EQ(step(), MctsIterationResult::aborted);
    reply = std::numeric_limits<double>::infinity();
    EXPECT_THROW(step(), std::invalid_argument);
    EXPECT_EQ(tree.front().visits, 1u);
}

TEST(MctsPoliciesTest, ScoresTerminalLeavesDirectly) {
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 1, 0).value();
    Policies policies;
    policies.leaf_value = [](auto, const auto&) -> std::optional<double> {
        ADD_FAILURE() << "Terminal leaf sent to evaluator";
        return std::nullopt;
    };
    MctsPlayer<Geometry> player({.simulation_limit = 3});
    player.set_policies(policies);
    const auto result = player.choose_move(board, Side::first, {});
    ASSERT_TRUE(result.mcts);
    EXPECT_EQ(result.mcts->completed_simulations, 3u);
    EXPECT_EQ(result.move, Move{0});
}
} // namespace
} // namespace pretahovana
