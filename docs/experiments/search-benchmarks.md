# Run the search benchmarks

## Build the Release benchmark

To benchmark search speed, build and run the standalone Release target:

```sh
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/bench-release --target search_benchmark
./build/bench-release/benchmarks/search_benchmark > build/bench-release/search.json
```

## Read the comparison

The benchmark compares a disabled transposition table with a 1 MiB table on
the first five games of the [versioned position dataset](../../benchmarks/positions/README.md), covering
opening, midgame, and six-empty-hole positions from seeds 42–46. Both searches
must finish depth six within two million nodes and agree on the move and score.
The JSON records the positions, build settings, nodes per second, completed
depth, cutoffs, and wall time. Compare timings from the same machine and build.

## Compare evaluation and search settings

To compare strategic features by final stones, build `evaluation_ablation` in
the same Release directory. The [evaluation experiment](../../benchmarks/evaluation-ablation/README.md)
includes the commands and paired-game results.
To tune combinations against the vulnerability baseline, run the
[weight search](../../benchmarks/weight-tuning/README.md).
Compare search latency and scoring at 1–8 workers with the
[concurrent search benchmark](../../benchmarks/concurrent-search/README.md).
Compare MCTS configurations against the frozen vulnerability player with the
[paired MCTS benchmark](../../benchmarks/mcts-tuning/README.md).

[Documentation index](../README.md)
