# Classical search results

## Does optimizing stones change the outcome?

Score search collected **381–359 stones** against win-proof search despite winning only nine of 20 games. Both players searched to a maximum depth of 37 with 2,950 ms per move. Each of ten openings was played from both seats. Five pairs ran concurrently, and a build overlapped part of the run. [Score-search benchmark](../../benchmarks/score-search/README.md)

With 300,000 nodes per move on twelve other opening pairs, the players tied at 444 stones and twelve wins each. Both the openings and the stopping rule changed. Reusing the same openings for both budgets would help explain why the margin disappeared.

## When did MCTS beat alpha-beta?

At 30 ms per move, the selected uniform-rollout MCTS player won 8 of 40 held-out games against depth-four alpha-beta. On the same twenty paired openings with up to 3,000 ms per move, uniform MCTS won 15. A capture-guided variant with a six-hole exact endgame won 23 and averaged 18.825 stones against 18.175. [MCTS settings and validation results](../../benchmarks/mcts-tuning/README.md)

The winning configuration also changed the exploration constant. Testing each change separately on fresh opening pairs would help isolate its contribution.
