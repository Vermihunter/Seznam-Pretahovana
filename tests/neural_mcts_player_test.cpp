#include <players/neural/neural_mcts_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Tree = MctsNodePool<Geometry>;

class FixedModel final : public PolicyValuePredictor<Geometry> {
public:
    explicit FixedModel(std::string id = "highest-hole") : PolicyValuePredictor(std::move(id)) {}
    mutable int calls{};

private:
    Prediction predict_nonterminal(const Position& position) const override {
        ++calls;
        Prediction result{.value = 0.5};
        result.priors[std::bit_width(position.board.legal_moves()) - 1] = 1.0;
        return result;
    }
};

TEST(NeuralMctsTest, OnePredictionPerNodeGuidesExpansionAndAlternatesBackup) {
    Tree nodes{{0, {}, Side::first}};
    FixedModel model;
    std::vector<MctsNodeId> path;
    const auto step = [&] {
        return run_neural_mcts_iteration(nodes, path, 4.0, model, [] { return false; });
    };

    ASSERT_EQ(step(), MctsIterationResult::completed);
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[1].incoming_move, Move{6});
    EXPECT_EQ(model.calls, 2); // Root initialization and the first leaf.
    EXPECT_DOUBLE_EQ(nodes[0].value_sum, -0.5);
    EXPECT_DOUBLE_EQ(nodes[1].value_sum, 0.5);

    ASSERT_EQ(step(), MctsIterationResult::completed);
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_EQ(nodes[2].incoming_move, Move{5});
    EXPECT_EQ(model.calls, 3);
    EXPECT_DOUBLE_EQ(nodes[0].value_sum, 0.0);
    EXPECT_DOUBLE_EQ(nodes[1].value_sum, 0.0);
    EXPECT_DOUBLE_EQ(nodes[2].value_sum, 0.5);
}

TEST(NeuralMctsTest, DiscardsLateLeafAndCanRetryWithoutCountingItTwice) {
    Tree nodes{{0, {}, Side::first}};
    FixedModel model;
    std::vector<MctsNodeId> path;
    const auto late = [&] { return model.calls >= 2; };
    ASSERT_EQ(run_neural_mcts_iteration(nodes, path, 1.0, model, late),
              MctsIterationResult::aborted);
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[0].visits, 0u);
    EXPECT_EQ(nodes[1].visits, 0u);
    EXPECT_FALSE(nodes[1].prediction);
    ASSERT_EQ(run_neural_mcts_iteration(nodes, path, 1.0, model, [] { return false; }),
              MctsIterationResult::completed);
    EXPECT_EQ(model.calls, 3);
    EXPECT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[1].visits, 1u);
}

TEST(NeuralMctsTest, UsesExactTerminalRewardAndRootEndgameSolver) {
    const auto board = Board<Geometry>::from_stones(0b0111111, 0).value();
    auto model = std::make_shared<FixedModel>();
    Tree nodes{{0, board, Side::first}};
    std::vector<MctsNodeId> path;
    ASSERT_EQ(run_neural_mcts_iteration(nodes, path, 1.0, *model, [] { return false; }),
              MctsIterationResult::completed);
    EXPECT_EQ(model->calls, 1); // Only the nonterminal root.
    EXPECT_DOUBLE_EQ(nodes[0].mean_value(), 1.0);

    NeuralMctsPlayer<Geometry> player({.simulation_limit = 10, .endgame_empties = 1}, model);
    const auto result = player.choose_move(board, Side::first, {});
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.exact_score, 7);
    EXPECT_EQ(model->calls, 1);
}

TEST(NeuralMctsTest, RootOverrideLeavesDescendantSelectionToTheModel) {
    Tree nodes{{0, {}, Side::first}};
    FixedModel model;
    std::vector<MctsNodeId> path;
    std::array<double, Geometry::board_size> root_priors{
        1}; // Explore hole 0 instead of the model's hole 6.
    for (int i = 0; i < 2; ++i) {
        ASSERT_EQ(run_neural_mcts_iteration(
                      nodes, path, 4, model, [] { return false; }, &root_priors),
                  MctsIterationResult::completed);
    }
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_EQ(nodes[1].incoming_move, Move{0});
    EXPECT_EQ(nodes[2].incoming_move, Move{6});
    EXPECT_DOUBLE_EQ(nodes[0].prediction->priors[6], 1);
}

TEST(NeuralMctsTest, EachSearchUsesOneFreshRootDrawAndKeepsCachedModelPriors) {
    const MctsOptions options{.uct_exploration = 4, .simulation_limit = 24, .seed = 42};
    const DirichletRootNoise noise{.alpha = 0.4, .fraction = 1};
    auto model = std::make_shared<FixedModel>();
    NeuralMctsPlayer<Geometry> player(options, model, 100, noise);
    std::mt19937 rng(options.seed);
    const Board<Geometry> board;
    const auto original = model->predict({board, Side::first})->priors;
    const auto stop = [] { return false; };

    for (int search = 0; search < 2; ++search) {
        const auto sampled = noise.mix(board, original, rng);
        Tree nodes{{0, board, Side::first}};
        std::vector<MctsNodeId> path;
        for (int i = 0; i < options.simulation_limit; ++i) {
            ASSERT_EQ(run_neural_mcts_iteration(nodes, path, options.uct_exploration, *model, stop,
                                                &sampled),
                      MctsIterationResult::completed);
        }
        for (const auto& node : nodes) {
            if (node.prediction) {
                EXPECT_EQ(node.prediction->priors,
                          model->predict({node.board, node.to_move})->priors);
            }
        }
        const auto target = mcts_root_result(nodes, 0).policy_target().value();
        player.choose_move(board, Side::first, {});
        ASSERT_TRUE(player.root_policy_target());
        EXPECT_EQ(player.root_policy_target()->probabilities, target.probabilities);
    }
}

TEST(NeuralMctsTest, TrainingTargetSurvivesRerootWithNoRoomForNewSimulations) {
    auto model = std::make_shared<FixedModel>();
    NeuralMctsPlayer<Geometry> player({.uct_exploration = 4.0, .simulation_limit = 20}, model);
    Board<Geometry> board;
    const auto first = player.choose_move(board, Side::first, {.node_limit = 3});
    ASSERT_EQ(first.move, Move{6});
    ASSERT_TRUE(board.play(Side::first, *first.move));
    const auto reply = player.choose_move(board, Side::second, {.node_limit = 2});
    ASSERT_EQ(reply.mcts->reused_nodes, 2u);
    EXPECT_EQ(reply.mcts->completed_simulations, 0u);
    const auto target = player.root_policy_target();
    ASSERT_TRUE(target);
    EXPECT_EQ(target->simulations, 1u);
    EXPECT_DOUBLE_EQ(target->probabilities[5], 1.0);
    player.reset();
    EXPECT_FALSE(player.root_policy_target());
}

TEST(NeuralMctsTest, RespectsNodeLimitAndReusesPredictionsOnlyForTheSameModel) {
    auto model = std::make_shared<FixedModel>();
    NeuralMctsPlayer<Geometry> player({.uct_exploration = 4.0, .simulation_limit = 20}, model);
    Board<Geometry> board;
    const auto search = [&](Side side, std::uint64_t nodes) {
        return player.choose_move(board, side, {.node_limit = nodes});
    };
    EXPECT_EQ(search(Side::first, 1).mcts->completed_simulations, 0u);
    EXPECT_EQ(model->calls, 0);
    const auto first = search(Side::first, 3);
    EXPECT_EQ(first.mcts->completed_simulations, 2u);
    ASSERT_EQ(first.move, Move{6});
    ASSERT_TRUE(board.play(Side::first, *first.move));
    const auto reply = search(Side::second, 3);
    EXPECT_EQ(reply.mcts->reused_nodes, 2u);
    EXPECT_EQ(model->calls, 4); // One new leaf after retaining the subtree.
    ASSERT_EQ(reply.move, Move{5});
    ASSERT_TRUE(board.play(Side::second, *reply.move));

    auto replacement = std::make_shared<FixedModel>("new-checkpoint");
    player.set_predictor(replacement);
    EXPECT_FALSE(player.root_visit_distribution());
    EXPECT_EQ(search(Side::first, 2).mcts->reused_nodes, 0u);
    EXPECT_EQ(replacement->calls, 2);
}

} // namespace
} // namespace pretahovana
