# Evaluate a search leaf

## Read a score in stones

The default material evaluator returns the mover’s stone count minus the opponent’s. A 7–5 lead is +2 for the leading side and −2 for the other. On an unfinished board this is a snapshot: a later placement can flip several stones. Early in the game a shallow search can miss the reply that reverses a lead. [Material evaluator](../../include/evaluation/material_evaluator.hpp) · [Capture rules](../engine/rules.md)

## Estimate final stones in the score player

`alpha-beta-score` uses four sets of fitted weights. It changes sets at 14, 20
and 26 occupied holes. The 31 features include material, support, vulnerable
stones and boundary control. Six rotated views of the corners add local shape
information. The evaluator expresses its estimate in sixteenths of a stone.
This lets search distinguish close moves. Completed searches to a full board
still report the exact integer margin. [Evaluator](../../include/evaluation/features/stone_margin.hpp) · [Fitting and measurements](../../benchmarks/final-alpha-beta/README.md)

## Estimate exposure to capture

The vulnerability term counts distinct enemy stones the mover could flip next, minus friendly stones vulnerable to the opponent. Two legal placements threatening the same enemy stone count once for vulnerability. The separate capture-opportunities term counts both placements. [Weighted evaluator](../../include/evaluation/weighted_evaluator.hpp)


## Inspect feature contributions

To try strategic weights in a local C++ tournament, pass a `WeightedEvaluator`
to the alpha-beta player. This example gives an extra point for each permanent
friendly stone and each vulnerable enemy stone, relative to the opponent.

```cpp
#include <players/classical/alpha_beta_player.hpp>
#include <tournament/tournament.hpp>
#include <evaluation/weighted_evaluator.hpp>

using namespace pretahovana;
const WeightedEvaluator<> evaluator({.permanent = 1, .vulnerability = 1});
AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> strategic({.max_depth = 4}, evaluator);
AlphaBetaPlayer<> material({.max_depth = 4});
auto games = run_paired_tournament(strategic, material, 100, 42);
```

`evaluator.breakdown(board, side)` gives each feature's signed contribution.
The weighted evaluator clamps their sum to the possible stone margin. A finished board
always uses the actual margin.

## Change weights by game phase

Use `PhaseEvaluator` from `<evaluation/phase_evaluator.hpp>` to supply separate opening,
midgame, and endgame weights. The evaluator selects weights for each position
searched. Opening lasts while more than two thirds of the holes are empty,
midgame while more than one third are empty, and endgame covers the rest.
On the 37-hole board the transitions occur at 24 and 12 empty holes.

```cpp
const EvaluationWeights baseline{.vulnerability = 1};
auto endgame = baseline;
endgame.permanent = 1;
const PhaseEvaluator<> phased(baseline, baseline, endgame);
AlphaBetaPlayer<CompetitionGeometry, PhaseEvaluator<>> player({.max_depth = 4}, phased);
```

## What was measured?

At depth three, adding unit vulnerability to material won 83 of 100 held-out games against material alone. The extra feature also cost more per evaluation. Those paired results establish a comparison for the tested openings and depth. A different deadline or combination of features needs its own run. [Evaluation ablation](../../benchmarks/evaluation-ablation/README.md) · [Weight tuning](../../benchmarks/weight-tuning/README.md)

[Algorithms index](README.md) · [Documentation index](../README.md)
