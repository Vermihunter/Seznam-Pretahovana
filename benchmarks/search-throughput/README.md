# Search throughput

## Run the comparison

```sh
cmake --preset release
cmake --build --preset release --target search_benchmark
./build/presets/release/benchmarks/search_benchmark > build/search-throughput.json
```

## Interpret the results

The driver searches 15 frozen positions with and without a 1 MiB transposition table. Each search must complete depth six, and both variants must agree on the move and score. Compare node counts and cutoffs for changes in search work, and nodes per second for timing. [M8.1 baseline measurements](../results/refactoring-baseline-m8-1.json)
