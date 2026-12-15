# Choosing the final classical player

Use `alpha-beta-score` (`frozen` in the training roster). It takes the highest-valued move available within its search budget and tries to prove the final stone margin in the endgame. The two comparisons below answer different questions.

## Did the update improve on the previous release?

We compiled the previous `main` score player at `3e22511` and the release player with the same GCC 11.4 flags on a Ryzen 7 5800H. Both played each four-stone opening twice, once from each seat, with depth capped at 37. The node-limited match measures how effectively the players use a fixed amount of search. The timed match measures what they can achieve under the same decision clock using a separate set of openings. All 80 openings are distinct under board rotations and reflections.

| Budget per decision | Seat-swapped openings | Release stones | Previous stones | Release wins |
|---|---:|---:|---:|---:|
| 250,000 nodes | 64 | 2,720 | 2,016 | 110/128 |
| 3,000 ms | 16 | 660 | 524 | 26/32 |

All 32 clocked games finished within the deadline. At 250,000 nodes, the release won all 64 games as first and 46 as second. Across each pair it collected more stones than the previous player. The driver validates every accepted move and capture against a separate board implementation. The CSVs contain the starting boards and ordered moves. [Fixed-node games](head-to-head.csv) · [Three-second games](head-to-head-timed.csv)

## Which finalist should face the training Owl?

Each player played 50 games per seat against official level 13. All 300 games finished within the deadline. The server chose openings independently. The sample numbers in the CSV identify games within each player and seat.

| Player | First-seat stones | Second-seat stones | Total stones | Wins (first + second) |
|---|---:|---:|---:|---:|
| Frozen score search | 1,095 | **884** | 1,979 | 50 + 11 |
| Two-turn opening book | **1,132** | 865 | **1,997** | 50 + 11 |
| Owl-response search | 1,105 | 863 | 1,968 | 50 + 10 |

The book finished 18 stones ahead overall. Its lead came from the first seat, where all three players ran the same search. From the second seat, where the experimental players changed their opening decisions, frozen earned 19 more stones than the book and 21 more than Owl-response. With different openings, those differences alone cannot establish which policy is strongest. We kept the standalone score player: neither opening variant demonstrated a gain on its target seat in this trial. [Per-game awards](owl-level-13.csv) · [Historical level-14 competition result](../../docs/competition/results.md)

## What changed in the player?

- **Opening and middle game.** The player estimates the final stone margin from 31 features and six local corner patterns. Features describe material, potential captures, support, and control near the boundary. Reflection-equivalent corners share weights. Four sets of coefficients cover different stages of play. A sixteenth of a stone distinguishes close moves during search; terminal scores are actual stone margins. Equal root scores retain the first move in search order for this player. [Evaluator](../../include/evaluation/features/stone_margin.hpp) · [Corner encoding](../../include/evaluation/features/corner_patterns.hpp)
- **Shared search.** The engine identifies flippable enemies once per position and reuses them when ordering and applying legal moves. Fully keyed cache entries preserve score bounds. The portable and native implementations use the same rules. [Capture ordering](../../include/search/alphabeta/classical_move_order.hpp) · [Capture equivalence tests](../../tests/captures_test.cpp)
- **Endgame.** With at most 18 holes empty, the player sets aside work for a legal fallback and searches for achievable stone totals. Distant permanent stones contribute a constant offset when the solver reuses a local bound. The last two placements can be checked directly. For all 666 pairs of final empty holes, a test tries both sides to move and checks the reported margin and the chosen move against exhaustive enumeration. [Proof implementation](../../src/search/alphabeta/score_player.cpp) · [Endgame tests](../../tests/score_proof_test.cpp)

The evaluator uses compiled coefficients from the frozen experiment. The fit used 12,000 self-play games at 1,400 nodes per move, followed by 8,000 at 5,500 nodes. The second batch carried triple weight. Every eighth game in each batch was held out of fitting. The fitting script reads space-separated rows of game index, occupied-cell count, final margin, friendly and enemy bitmasks, then the feature counts. The release includes the fitted tables; the historical self-play rows are not bundled. [Fit procedure](fit_corner_patterns.py) · [Shipped coefficients](../../include/evaluation/features/corner_weights.hpp)

## Reproduce the local comparison

From the repository root, build each player against its own headers. The benchmark takes two engine executable paths. The node test uses 64 fixed seeds; the clock test uses 16 different seeds. Clock results depend on hardware and load. A timed-out player receives zero stones, and its opponent receives its pre-move stone count.

```sh
out=build/final-comparison
mkdir -p "$out/previous"
git archive 3e22511 include src/search/alphabeta | tar -x -C "$out/previous"
for version in previous release; do
    src=.
    if [ "$version" = previous ]; then src="$out/previous"; fi
    c++ -std=c++23 -O3 -march=native -DNDEBUG -I"$src/include" \
        benchmarks/final-alpha-beta/engine.cpp "$src/src/search/alphabeta/score_player.cpp" \
        -o "$out/$version-engine"
done
python3 benchmarks/final-alpha-beta/compare.py "$out/previous-engine" "$out/release-engine" \
    --nodes 250000 --jobs 6 > "$out/fixed.csv"
python3 benchmarks/final-alpha-beta/compare.py "$out/previous-engine" "$out/release-engine" \
    --ms 3000 --jobs 6 > "$out/timed.csv"
```
