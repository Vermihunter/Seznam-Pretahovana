# Use a model in search

## Evaluate alpha-beta leaves

For deeper search, pass a `NeuralLeafEvaluator<>` holding the loaded predictor to
`AlphaBetaPlayer<CompetitionGeometry, NeuralLeafEvaluator<>>`. At the depth limit,
the network sees the side to move. A prediction of +0.5 on the 37-hole board
scores +19 stones. Terminal boards use the actual margin. Each move search owns
its transposition table, so cached scores only apply to that search and checkpoint.

## Order alpha-beta moves

Alpha-beta accepts an optional ordering predictor as its third constructor argument.
It searches the legal cached move first, then the previous principal variation's
move, then the remaining legal holes by decreasing policy probability. Ties use
the lower hole index. Zero-probability moves remain eligible. If inference
fails or the legal probabilities are invalid, search uses classical ordering.

```cpp
std::shared_ptr<const PolicyValuePredictor<>> model =
    neural::load_policy_value_predictor<>("build/teacher-model/best.pt", neural::select_device("cpu"));
AlphaBetaPlayer<> ordered({}, MaterialEvaluator<>{}, model);
AlphaBetaPlayer<CompetitionGeometry, NeuralLeafEvaluator<>> both({}, NeuralLeafEvaluator<>(model), model);
```

Omit the third argument to use classical ordering with either evaluator.

## Supply MCTS priors and values

For neural MCTS, pass the same predictor and your MCTS options to
`NeuralMctsPlayer<>` from `<players/neural/neural_mcts_player.hpp>`. PUCT uses the policy
priors from the first move selection. Each new nonterminal leaf supplies its
value and priors in one prediction. The player retains these predictions with
the game tree and clears them when `set_predictor` switches model IDs. The
configured endgame threshold still switches the root to the exact solver.

[Algorithms index](README.md) · [Documentation index](../README.md)
