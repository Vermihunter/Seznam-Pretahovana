# Collect a teacher game

## Write one game

`collect_teacher_game(game_id, opening_seed, teacher_options)` plays both sides
offline. The seed determines four random opening placements. On the competition
board, that leaves 33 pre-move samples. Each sample's value is the mover's
final stone count minus the opponent's, divided by the board size.

```cpp
#include <config/mcts_config.hpp>
#include <training/self_play/teacher_game.hpp>

using namespace pretahovana;
using namespace pretahovana::training;

void write_example(const std::filesystem::path& output) {
    MctsTeacherOptions teacher{.search = load_mcts_options()};
    if (auto game = collect_teacher_game(1, 42, teacher)) {
        DatasetWriter<> writer(output);
        writer.add_game(game->metadata, game->samples);
        writer.publish();
    }
}
```

## Record the policy target

For both classical and neural MCTS, `root_policy_target()` returns the probability
of each hole and the sum of completed child visits. Occupied and unvisited holes
have zero probability. Retained visits count, so this sum can exceed the current
turn's simulation budget. With zero completed child visits, the target is empty.

If two holes receive 3 and 1 completed child visits and all other counts are zero, their targets are 0.75 and 0.25. Both probabilities are saved even though only one move is played.

## Choose the played move

The teacher stores this target before applying the move. By default it plays
the most visited move. Set `teacher.sample_visits = true` to draw a move from
that same distribution. For example, `generate-dataset --output games --temperature 1.5
--greedy-from-ply 12` enables sampling with weights proportional to visits raised to
the power `1 / 1.5`. Larger temperatures give less-visited moves more weight.
At ply 12 (including the four opening placements), the teacher switches to the
most visited legal move. At temperature zero, ties favor the lowest hole index.

The default teacher plays greedily; `--sample-visits` alone uses temperature 1
throughout. The opening seed determines sampling, and each sample stores the
original visit target. Use `endgame_empties = 0` so MCTS supplies visits
through the final move. Pass `AlphaBetaOptions` instead to collect material
alpha-beta games with a one-hot target for the chosen move.

## Discard an interrupted game

An optional fourth argument is a cancellation callback, checked between moves
and before finalization. Cancellation or a search with no usable target returns
`std::nullopt` and discards every position from that game.

[Training index](README.md) · [Documentation index](../README.md)
