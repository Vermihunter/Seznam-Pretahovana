#!/usr/bin/env bash
set -euo pipefail

"$1" | jq -e '
  .dataset_version == 1 and .split == "tuning" and
  (.positions | length) == 15 and
  (.positions | map(.seed) | unique | length) == 5 and
  all(.positions[];
    . as $position |
    (.uncached.move == .cached.move) and (.uncached.score == .cached.score) and
    all(.uncached, .cached;
      .completed_depth == $position.target_depth and
      .nodes > 0 and .cutoffs > 0 and .wall_ms > 0 and .nodes_per_second > 0))
'
