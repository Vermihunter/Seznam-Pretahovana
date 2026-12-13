# Concurrent search benchmark

Run this target in Release mode on an otherwise idle machine.

```sh
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/bench-release --target concurrent_search_benchmark
./build/bench-release/benchmarks/concurrent_search_benchmark 16 6 25 > build/concurrent-search.json
```

The arguments are opening pairs (8–50), target depth (1–37) and the hard move
deadline in milliseconds. The example uses the defaults. Each run plays the
same frozen v1 tuning openings against greedy, once from each seat, at 1, 2, 4
and 8 workers. Each worker plays one game at a time. Each pair gets its own
players, and each alpha-beta move gets its own 1 MiB transposition table.
The search weights are material 1 and vulnerability 1.

The JSON reports the median, p95, p99 and maximum wall-clock latency of search
attempts, total nodes and a histogram of completed depths. Depth zero means
the player returned its fallback before completing depth one. The game runner
enforces the deadline around each complete player call. Late attempts count
toward latency and nodes, and the timed-out player forfeits its stones.
Scores and timeouts are reported separately for each seat. Games per second
includes both players, scheduling and game execution. Machine and build
settings are recorded alongside each comparison.

## Local results

On an AMD Ryzen 7 5800H (16 logical CPUs, GCC 11.4 Release), each worker
count played 32 games on seeds 42–57. With depth 4 and a five-second deadline,
all four runs visited exactly 1,065,682 nodes and averaged 29.94 stones.
Throughput rose from 19.2 games/s at one worker to 126.3 at eight workers.

With target depth 6 and a 25 ms deadline, the search player won all 32 games
at every worker count. Neither player timed out. Late-game positions with
fewer than six empty holes naturally finish at a shallower depth.

| Workers | Games/s | Search p99 (ms) | Attempts reaching depth 6 (of 528) | Mean search stones |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 4.1 | 24.01 | 197 | 29.34 |
| 2 | 8.1 | 24.01 | 190 | 29.47 |
| 4 | 16.0 | 24.01 | 190 | 29.47 |
| 8 | 31.8 | 24.01 | 190 | 29.47 |

[Full reports for both runs](../results/concurrent-search.json)
