# The policy/value network

## Encode the side to move

A competition position becomes 74 float32 values. The first 37 entries mark the mover’s stones in hole order. The next 37 mark the opponent’s stones. For example, an opponent stone at hole 18 sets entry 55 to one. An empty hole has zero in both planes. Changing the side to move swaps the planes. [Board encoder](../../include/neural/inference/board_encoding.hpp)

## Share features between two heads

The default network passes the input through three fully connected layers of width 128, each followed by ReLU. The last hidden vector feeds two linear heads. [Network implementation](../../src/neural/model/policy_value_network.cpp) · [Architecture defaults](../../include/neural/model/policy_value_options.hpp)

| Output | Interpretation |
| --- | --- |
| Policy, 37 logits | During inference, mask occupied holes before softmax. The remaining probabilities sum to one on a nonterminal board. |
| Value, one scalar | A tanh output estimates the mover’s final stone margin divided by 37. A 20–17 finish has target +3/37 for the winning side and −3/37 for its opponent. |

On a full board the predictor returns zero move probabilities and the exact normalized margin directly. [Predictor contract](../../include/neural/inference/policy_value_predictor.hpp)

## Where inference batches exist

The one-ply value player sends its successor positions together. For a batch of nonterminal boards, the Torch predictor computes their values in one forward pass. Neural alpha-beta evaluates one leaf per call, and neural MCTS requests a policy and value for one newly evaluated node at a time. Combining requests across search leaves or concurrent games would require a batching scheduler. [Value player](../../include/players/neural/neural_value_player.hpp) · [Torch predictor](../../include/neural/inference/torch_policy_value_predictor.hpp) · [Neural search](neural-search.md)

## What the benchmark measures

The paired player benchmark tested one pretrained checkpoint on four openings with swapped seats, a CPU and 100 ms per move. Its results describe those players and settings. The separate forward-pass benchmark measures synthetic batches already on the selected device. Neither experiment measures gains from reinforcement training or a CPU-to-GPU speedup. [Paired player results](../../benchmarks/neural-players/README.md) · [Inference benchmark](../experiments/inference-benchmark.md)
