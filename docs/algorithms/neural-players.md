# Use a neural player

## Save and restore weights

Use `save_model_checkpoint(path, *network, model_id)` to publish a checkpoint after
a training update. Choose a new model ID when weights change. The versioned file
contains the hex board size, feature encoding, network dimensions, and named float32 weights.
`load_model_checkpoint(path, expected_holes)` checks the file and restores the
network on CPU, including checkpoints saved from CUDA. Pass the restored network
and model ID to the predictor along with the desired inference device.

## Choose a move with the policy head

A neural build can use the trained policy directly through the player interface.
Load the checkpoint once, then call the same player on each turn.

```cpp
#include <players/neural/neural_policy_player.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>

using namespace pretahovana;
NeuralPolicyPlayer<> player(neural::load_policy_value_predictor<>(
    "build/teacher-model/best.pt", neural::select_device("auto")));
auto result = player.choose_move(board, side_to_move, limits);
```

## Score successors with the value head

Use `NeuralValuePlayer<>` from `<players/neural/neural_value_player.hpp>` with the same
checkpoint loader to look one move ahead. It evaluates legal successor boards
in a batch and chooses the move with the lowest predicted value for the opponent.
The final placement uses the exact stone margin.

[Algorithms index](README.md) · [Documentation index](../README.md)
