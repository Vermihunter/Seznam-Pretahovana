# Exact proofs with hex-board symmetry

Can a move guarantee at least 19 of the 37 stones against perfect replies? `symmetry_proof` plays each candidate as `x`, then searches the opponent's position to the end of the game with a one-point alpha-beta window. `win` and `loss` are proofs from the candidate's perspective. `unknown` means the search ran out of time.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target symmetry_proof
./build/benchmarks/symmetry_proof > symmetry-results.json
```

The default position comes from a level-13 training replay after 15 placements. The run compares holes 4, 9, 16, 22, 28, 32 and 33. Each search starts with a fresh 48 MiB table and gets 60 seconds after allocation. Searches run one at a time, alternating which table runs first for each hole. To reproduce a smaller comparison, pass the time limit in milliseconds, table capacity in MiB, a board in hole-index order (`x` to move), and the holes to test.

```sh
./build/benchmarks/symmetry_proof 60000 48 x.o...o.o..oooo..xooxx.xxxxx..oo....o 35 29 28
```

Both modes use the same search and replacement policy. The raw table keys on both players’ bitboards as supplied. The canonical table uses the lexicographically smallest pair across six rotations and six reflected rotations. It transforms stored moves into that orientation and maps them back on lookup. The competition board uses an extra 120 KiB of read-only permutation data shared by canonical tables. A cache hit counts any matching position, including an entry used only for move ordering.

## Results on the Ryzen 7 5800H

The Release run used GCC 11.4 with `-O3 -DNDEBUG`, one worker, and the same 48 MiB slot budget for each mode.

| Position and candidates | Raw outcome | Canonical outcome | Raw nodes | Canonical nodes | Raw search time | Canonical search time |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Replay, 15 stones, seven unresolved holes | 7 unknown | 7 unknown | 2,712,766,400 | 2,006,367,808 | 420.00 s | 420.00 s |
| Same replay, 21 stones, holes 35, 29, 28 | 3 losses | 3 losses | 304,133 | 314,305 | 60.45 ms | 84.71 ms |
| Fully symmetric control, center hole 18 | Win | Win | 12,374 | 1,250 | 2.38 ms | 0.45 ms |

On the seven time-limited searches, canonical keys increased the hit rate from 1.89% to 2.43%, while throughput fell from 6.46 to 4.78 million nodes per second. Keep raw keys for the asymmetric replay workload. On the constructed control, playing the center preserves all 12 orientations and the shared entries reduced the node count by about 90%. The time columns are totals from one run, so node counts on completed proofs are the more reproducible comparison.

```sh
./build/benchmarks/symmetry_proof 60000 48 o..o.xxx..xoox.oxo.oxo.xoox..xxx.o..o 18
```

[Full per-hole results and build metadata](../results/symmetry-proof-v1.json)
