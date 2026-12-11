#!/usr/bin/env bash
set -euo pipefail

benchmark=$1
"$benchmark" tuning all 1 | jq -e '
  .split == "tuning" and .seeds == [42] and .depth == 3 and
  ([.features[].feature] | sort) == ["capture_opportunities","connectivity","corner","edge",
    "interior","largest_capture","multi_capture_moves","permanent","vulnerability"] and
  .baseline_ns_per_eval > 0 and
  all(.features[];
    .ns_per_eval > 0 and
    (.candidate.mean_stones + .baseline.mean_stones == 37) and
    (.candidate.wins + .baseline.wins == 2) and
    (.mean_margin == .candidate.mean_stones - .baseline.mean_stones) and
    all(.candidate, .baseline;
      .timeouts == 0 and .wins == .as_first.wins + .as_second.wins and
      .mean_stones == (.as_first.mean_stones + .as_second.mean_stones) / 2))'
"$benchmark" held-out vulnerability 1 | jq -e '
  .split == "held-out" and .seeds == [7000] and [.features[].feature] == ["vulnerability"]'
if "$benchmark" held-out all; then exit 1; fi
if "$benchmark" tuning unknown; then exit 1; fi
if "$benchmark" tuning corner 0; then exit 1; fi
