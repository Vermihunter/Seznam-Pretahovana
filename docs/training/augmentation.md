# Apply a board symmetry

## Draw an orientation

For a training position, draw one of the hex board's 12 orientations in memory.
Both relative stone masks and the teacher's move probabilities follow the same
rotation or reflection. The final stone margin still belongs to the original
mover. The dataset stores one copy of each position.

```cpp
#include <training/dataset/dataset.hpp>
#include <training/dataset/symmetry_augmentation.hpp>

using namespace pretahovana::training;

TrainingDataset<> dataset("build/teacher-demo");
auto game = dataset.load_game(0);
std::mt19937 rng(42); // Keep this generator across draws.
auto sample = augment_sample(game.samples.front(), rng);
```

## Reproduce a transformation

For a specific orientation, pass an entry from
`pretahovana::HexSymmetry<>::all()` to `transform_sample`. Entry zero is the
original orientation. Use the same seed and sample order to replay random draws.

[Training index](README.md) · [Documentation index](../README.md)
