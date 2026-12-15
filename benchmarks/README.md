# Benchmarks

Choose a study below for its command, inputs and recorded findings. Run commands from the repository root unless a guide specifies otherwise.

## Alpha-beta search

| Study | Question |
| --- | --- |
| [Final classical player](final-alpha-beta/README.md) | How did the release change score search, and how did the finalists perform against level 13? |
| [Search throughput](search-throughput/README.md) | How does a transposition table affect search speed and node count at fixed depth? |
| [Capture ordering](capture-ordering/README.md) | How does changing move order affect the work needed to search the same positions? |
| [Cache reuse](cache-reuse/README.md) | Does retaining search results between turns improve decisions or match scores? |
| [Concurrent search](concurrent-search/README.md) | How do worker count and deadlines affect latency and scoring? |
| [Deadline polling](deadline-polling/README.md) | How much does batching clock checks change throughput and deadline overshoot? |
| [Score search](score-search/README.md) | Which player collects more stones when score search faces win-proof search? |
| [Symmetry proof](symmetry-proof/README.md) | Can board symmetries reduce the work required to prove a winning move? |

## Evaluation and player comparisons

| Study | Question |
| --- | --- |
| [Evaluation ablation](evaluation-ablation/README.md) | Which individual evaluation features improve on material alone? |
| [Weight tuning](weight-tuning/README.md) | Which combinations of weights hold up on unseen openings? |
| [MCTS rollouts](mcts-rollouts/README.md) | How do rollout policy, tree allocation and exact endgames affect MCTS? |
| [MCTS tuning](mcts-tuning/README.md) | Which MCTS settings perform best against the frozen alpha-beta opponent? |
| [Neural players](neural-players/README.md) | How do the checkpoint’s players perform against classical opponents? |

## Shared inputs and results

- [Positions](positions/README.md) contains frozen tuning and held-out boards.
- [Results](results/) contains recorded JSON reports. Individual study guides identify the relevant measurements.
- [Match helpers](common/evaluation_match.hpp) provide shared opening-pair and scoring logic.
