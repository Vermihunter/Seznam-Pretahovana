# Capture-guided MCTS rollouts

Both policies played depth-4 material alpha-beta on the same ten openings (seeds 42–51), once from each seat. The Release build used one tournament worker, the default exploration constant, MCTS seed 42, and a cap of 1,000 simulations per move.

| Move deadline | Rollout policy | MCTS wins | Mean MCTS stones | Mean completed simulations per move |
| --- | --- | ---: | ---: | ---: |
| Unlimited | Uniform random | 4/20 | 15.15 | 1,000 |
| Unlimited | Capture gain | 12/20 | 18.30 | 1,000 |
| 30 ms | Uniform random | 4/20 | 15.50 | 912 |
| 30 ms | Capture gain | 3/20 | 14.75 | 484 |

In a separate Release timing run, 10,000 complete rollouts per policy from those openings averaged 42 µs for uniform random and 169 µs for capture gain. Capture gain improved the score at equal simulation counts. On this machine the extra evaluation cost reduced the number of simulations that fit into 30 ms. Timed results depend on hardware and load.

To replay from the repository root with a Release tournament binary:

```sh
jq '.rollout = "capture_gain"' config/mcts.json > /tmp/mcts-capture.json
./build/app/tournament/tournament --player-a mcts --player-b alpha-beta \
    --max-depth 4 --games 20 --seed 42 --threads 1 --mcts-config /tmp/mcts-capture.json
```

Omit `--mcts-config` for uniform random. Add `--move-time-ms 30` for the timed comparison.

## Tenfold simulation budget

With `"simulation_limit": 10000`, both policies played the same openings and seats against the same opponent. Four workers per tournament ran games in parallel without a deadline. Every MCTS turn completed 10,000 simulations.

| Rollout policy | MCTS wins | Wins as first | Wins as second | Mean MCTS stones | Mean time per MCTS move |
| --- | ---: | ---: | ---: | ---: | ---: |
| Uniform random | 11/20 | 8/10 | 3/10 | 18.55 | 250 ms |
| Capture gain | 14/20 | 9/10 | 5/10 | 20.15 | 847 ms |

Repeating the 10,000-simulation capture-guided matchup with tree reuse produced
17/20 wins (10/10 as first, 7/10 as second) and 20.00 mean stones. MCTS kept a matching
subtree on all 310 turns after its first turn in each game. Each of the 330 turns still
completed 10,000 new simulations. The fresh-tree baseline above won 14/20 on the same openings.
