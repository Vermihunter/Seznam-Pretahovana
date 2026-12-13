# Evaluation weight tuning

Run the paired grid search from the project root.

```sh
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/bench-release --target weight_tuning
./build/bench-release/benchmarks/weight_tuning benchmarks/weight-tuning/weight-grid.json > build/weight-tuning.json
jq '{weights: .selected, validation: .validation.result}' build/weight-tuning.json
```

Edit a copy of `weight-grid.json` to change the integer weights, search depth,
move deadline or number of opening pairs (1–50). Every candidate plays every
tuning opening twice, once from each seat, against the same opponent. That
opponent has material and vulnerability at 1. Candidates keep material at 1
and vary vulnerability, largest capture and capture opportunities. Other
weights are zero for both players.

Selection uses the mean awarded stone margin, deducting an additional 37 stones
per candidate timeout before averaging. A tie favors the baseline if it is in
the grid, then the first tied combination in config order. Only the selected
combination plays the validation match. Its openings come from seeds starting
at 45100, skipping duplicate boards and boards in either frozen v1 split.
The JSON records the configuration, tuning seeds, validation boards and seeds,
and scores for each seat.

## Depth-three experiment

The default grid played 1,200 tuning games on seeds 42–91. All 11 challengers
scored below the incumbent on mean margin. The closest challenger used material
1 and capture opportunities 1, with vulnerability and largest capture both 0.
It won 40/100 and averaged 18.20 stones to the incumbent's 18.80. Adding
largest capture 1 to the incumbent won 49/100, with a larger deficit of 1.40
stones per game.

The selected weights were material 1 and vulnerability 1. On fresh seeds
45100–45149 the selected evaluator therefore played an identical opponent.
Swapping seats gave each player 50 wins and 18.50 mean stones, as expected
for deterministic self-play. All 1,300 games finished without a timeout.

[Full configuration, opening seeds and results](../results/weight-tuning-v1.json)

## Depth and capture weights

Three challengers played the vulnerability baseline at both depths, each on
the same two sets of 50 openings. Both players used the indicated depth and a
five-second move deadline. The two depth-three tuning matchups that overlap
the original grid reproduced their scores. All evaluators kept material at 1.

| Challenger | Depth 3 tuning margin | Depth 3 validation margin | Depth 4 tuning margin | Depth 4 validation margin |
| --- | ---: | ---: | ---: | ---: |
| Capture opportunities | −0.60 | −0.60 | −0.64 | +0.44 |
| Vulnerability + largest capture | −1.40 | −1.02 | −0.84 | −0.96 |
| 2 × vulnerability − capture opportunities | −14.90 | −15.16 | −7.10 | −5.30 |

Margins are challenger stones minus baseline stones per game. Capture
opportunities counted each placement that could flip a stone. Vulnerability
counted each vulnerable stone once. The last challenger deducted a point for
each additional way to capture the same stone.

Capture opportunities was the only challenger with a positive margin on
either depth-four split. A separate confirmation matched it against the same
baseline on 200 previously unused openings (seeds 96000–96199), playing
both seats at depth four. Capture opportunities won 198/400 and averaged
18.5025 stones to vulnerability's 18.4975. Its mean margin was +0.005
stones per game. The approximate 95% interval was −0.36 to +0.37, using the
standard error of the 200 opening-pair means. Neither player timed out in
any of the 1,600 games. This gives little reason to change the baseline.

[Match configurations, side results and confirmation scores by opening](../results/weight-depth-comparison.json)
