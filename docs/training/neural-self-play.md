# Generate games from a neural checkpoint

## Run self-play

In a LibTorch-enabled build, `nn-self-play` loads a frozen checkpoint once for both
seats. The example uses the checkpoint from the [supervised quickstart](quickstart.md). Each game starts with four seeded random placements. Its 33 remaining
positions are saved with the full root visit policy and the mover's final stone margin.

```bash
mkdir -p datasets
./build-neural/app/nn-self-play/nn-self-play --model build/teacher-model/best.pt --output datasets/self-play \
  --games 8 --threads 2 --seed 42 --simulations 64 --device cpu \
  --temperature 1 --greedy-from-ply 12 --root-alpha 0.3 --root-fraction 0.25
```

## Control exploration and resume

Temperature controls which move is
played. The noise fraction controls how much exploration is mixed into each root
search. Set either to zero to disable the corresponding randomness. Each shard
records the checkpoint ID, payload checksum, search settings and game seed.
Interrupt and rerun the same command to reuse completed games. The published
dataset can be passed directly to `nn-train --dataset`.

[Training index](README.md) · [Documentation index](../README.md)
