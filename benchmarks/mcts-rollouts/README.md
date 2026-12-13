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

## Node allocation and tree reuse

The allocation benchmark runs one capture-guided search from opening seed 42, as first,
with search seed 42 and 10,000 simulations. Both revisions expanded 10,001 nodes and
chose hole 25. Valgrind DHAT measured process-wide allocations and peak live heap.
Throughput is the median of eight native runs per revision, alternating run order
with GCC 11.4 and `-O3 -DNDEBUG`.

| Opening search | Tree reuse baseline (`52da6f2`) | Block storage and reusable path |
| --- | ---: | ---: |
| Heap allocations | 34,825 | 6,524 |
| Peak live heap (bytes) | 2,123,760 | 1,005,040 |
| Simulations per second | 6,104 | 6,090 |

The baseline rebuilt a vector for the selected path on each simulation and copied
the node array as it grew. Reusing the path and growing nodes in blocks reduced
peak heap by 53%. Measured throughput differed by 0.2%.

To reproduce the opening benchmark, compile the same driver against each revision.
Run the binary directly for timing and under DHAT for heap measurements.

```sh
g++ -std=c++23 -O3 -DNDEBUG -g -Iinclude benchmarks/mcts-rollouts/mcts_allocation.cpp \
    src/search/mcts/mcts_options.cpp -o /tmp/mcts-allocation
/tmp/mcts-allocation
valgrind --tool=dhat --dhat-out-file=/tmp/mcts-allocation.dhat /tmp/mcts-allocation
```

With a 30 ms move deadline, both revisions played depth-4 material alpha-beta on
the same ten paired openings, using capture-guided rollouts, a 10,000-simulation
cap and one worker. Neither player timed out.

| Tree storage | Wins | Wins as first | Wins as second | Mean MCTS stones | Mean simulations per MCTS move |
| --- | ---: | ---: | ---: | ---: | ---: |
| Tree reuse baseline | 3/20 | 3/10 | 0/10 | 15.65 | 1,093 |
| Block storage and reusable path | 6/20 | 3/10 | 3/10 | 15.75 | 1,095 |

These twenty timed games per revision give a small sample. Deadline timing can change
which simulation finishes last and which move each player selects.

Repeating the 20 games without a deadline gave identical moves, MCTS visit counts and
final boards on both revisions. Each won 17/20 and averaged 20.00 stones.

## Exact root endgames

With `"endgame_empties": 6`, the solver completed all 60 eligible turns in the
same 20-game, 10,000-simulation matchup against depth-4 material alpha-beta
(seeds 42–51, both seats, four workers, no deadline). Both configurations won
17/20 and averaged 20.00 stones. On the eligible turns, mean thinking time
was 0.17 ms with the solver and 66.71 ms with MCTS alone. These timings are
from separate local runs.
