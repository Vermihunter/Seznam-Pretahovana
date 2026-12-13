# Configure evaluation weights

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
The search clamps their sum to the possible stone margin. A finished board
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

[Algorithms index](README.md) · [Documentation index](../README.md)
