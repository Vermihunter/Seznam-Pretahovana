# Evaluation feature experiment

Each candidate adds one feature at weight 1 to material at weight 1. Its opponent
uses the material-only evaluator. Both use depth-three iterative deepening, a
1 MiB transposition table, and a five-second move deadline. Each pair starts
from the same frozen four-ply opening and swaps the two players between games.

From the project root, run the tuning split and select the feature with the
highest mean final stone margin. Then run that feature on the held-out split.

```sh
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/bench-release --target evaluation_ablation
bench=./build/bench-release/benchmarks/evaluation_ablation
"$bench" tuning all > build/ablation-tuning.json
winner=$(jq -r '.features | max_by(.mean_margin) | .feature' build/ablation-tuning.json)
"$bench" held-out "$winner" > build/ablation-held-out.json
```

The optional last argument limits the number of opening pairs. For example,
`"$bench" tuning vulnerability 5` plays ten games. The JSON reports awarded
stones, wins and timeouts for each seat. Mean margin is the candidate's average
final stones minus the opponent's. The timing measures evaluator calls on the
same opening, midgame and endgame boards from each seed, repeated 128 times.
Times depend on the machine and build.

## Results on dataset v1

The tuning split used seeds 42–91, giving 100 games per feature. First-seat
and second-seat wins are each out of 50. Timings are rounded nanoseconds per
evaluation on an AMD Ryzen 7 5800H with GCC 11.4 in Release mode.

| Feature | Mean stones | Mean margin | Wins | Wins as first | Wins as second | ns/eval |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Vulnerability | 22.47 | +7.94 | 86 | 46 | 40 | 55 |
| Largest capture | 22.26 | +7.52 | 84 | 45 | 39 | 88 |
| Capture opportunities | 21.99 | +6.98 | 85 | 44 | 41 | 60 |
| Connectivity | 19.63 | +2.26 | 67 | 42 | 25 | 54 |
| Multi-capture moves | 19.27 | +1.54 | 54 | 41 | 13 | 90 |
| Permanent stones | 19.07 | +1.14 | 53 | 35 | 18 | 32 |
| Corner | 18.61 | +0.22 | 43 | 31 | 12 | 20 |
| Edge | 17.19 | −2.62 | 34 | 25 | 9 | 22 |
| Interior | 16.95 | −3.10 | 47 | 36 | 11 | 22 |

Vulnerability led on tuning margin and won **83 of 100** held-out games
(seeds 7000–7049). It averaged **22.65 stones** to material's **14.35**, a
margin of **+8.30**. It won 46 games as first and 37 as second. Across both
splits, neither player timed out. On the held-out boards vulnerability took
about 55 ns per evaluation and material took about 5 ns.

These results measure each feature individually at unit weight and depth three.
Interactions between features and the best weights are separate experiments.
