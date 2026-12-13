# How MCTS selects a child

## UCT balances value and visits

Each child stores a mean reward for **its own side to move**. For a visited child, UCT uses the negated mean for its parent and adds an exploration bonus proportional to `sqrt(log(parent visits) / child visits)`. With other inputs equal, a less visited child gets a larger bonus. An unvisited child has infinite UCT score. [UCT score](../../include/search/mcts/uct_score.hpp)

## PUCT uses the policy prior

PUCT scales exploration by the model’s prior for the legal action. Its bonus is `c * prior * sqrt(max(1, parent visits)) / (1 + child visits)`. The first selection can therefore follow a prior even before the root has a visit. Neural MCTS also uses the model’s value at a nonterminal leaf. [PUCT score](../../include/search/mcts/puct_score.hpp) · [Neural search](neural-search.md)

## Why the reward changes sign

Suppose a rollout finishes 20–17 for the leaf’s side. Classical MCTS backs up +3/37 at the leaf, −3/37 at its parent and +3/37 at its grandparent. Each node increments its visit count once. This estimates a margin under the sampled continuations. A visit count alone cannot certify a forced win. [Terminal reward](../../include/search/mcts/mcts_reward.hpp) · [Backpropagation](../../include/search/mcts/mcts_backpropagation.hpp)

## Compare under a fixed budget

A wider opening spreads a fixed simulation budget across more legal holes. The rollout policy and the turn deadline therefore matter when comparing players. At the three-second local budget on 20 paired openings, uniform MCTS lost 15–25 to depth-four vulnerability alpha-beta. Capture-guided MCTS with a different exploration setting and an exact last-six solver won 23–17. Several settings changed together, so this comparison cannot isolate the effect of rollouts alone. [Competition-budget experiment](../../benchmarks/mcts-tuning/README.md#competition-search-budget)

A follow-up experiment would hold exploration, endgame threshold, seeds and deadline fixed and vary only the rollout policy. Both policies are already implemented. [Rollout experiments](../../benchmarks/mcts-rollouts/README.md)
