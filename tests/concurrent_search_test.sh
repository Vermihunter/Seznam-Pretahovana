#!/usr/bin/env bash
set -euo pipefail

bench=$1
"$bench" 8 1 5000 | jq -e '
  .seeds == [42,43,44,45,46,47,48,49] and
  (.hardware.architecture | length > 0) and (.build.compiler | length > 0) and
  [.runs[].workers] == [1,2,4,8] and
  ([.runs[].search.mean_stones] | unique | length) == 1 and
  ([.runs[].nodes] | unique | length) == 1 and
  all(.runs[];
    .games == 16 and .moves == 8 * 33 and .depth_counts == {"1":264} and
    .nodes > .moves and .search.timeouts == 0 and .greedy.timeouts == 0 and
    .search.mean_stones + .greedy.mean_stones == 37 and
    .search.wins + .greedy.wins == .games and .games_per_second > 0 and
    (.latency_ms | .p50 <= .p95 and .p95 <= .p99 and .p99 <= .max))'

# With an expired deadline the first mover forfeits each game, even with a legal fallback.
"$bench" 8 3 0 | jq -e '
  all(.runs[]; .moves == 8 and .nodes == 0 and .depth_counts == {"0":8} and
    .search.timeouts == 8 and .greedy.timeouts == 8)'

if "$bench" 4 1 20; then exit 1; fi
if "$bench" 8 0 20; then exit 1; fi
