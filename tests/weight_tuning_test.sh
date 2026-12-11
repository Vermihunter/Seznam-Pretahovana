#!/usr/bin/env bash
set -euo pipefail

tuner=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
jq '.depth = 1 | .pairs = 2 | .grid.vulnerability = [1,2] |
    .grid.largest_capture = [0] | .grid.capture_opportunities = [0,1]' "$2" > "$tmp/config.json"
"$tuner" "$tmp/config.json" > "$tmp/report.json"
jq -e --slurpfile config "$tmp/config.json" '
  .config == $config[0] and .tuning.seeds == [42,43] and
  (.validation.openings | length) == 2 and
  (.validation.openings | map(.seed)) == [45100,45101] and
  (.tuning.candidates | length) == 4 and
  ([.tuning.candidates[].weights] | unique | length) == 4 and
  (.selected == .validation.result.weights) and
  (. as $r | any(.tuning.candidates[]; .weights == $r.selected and
    .selection_score == ([$r.tuning.candidates[].selection_score] | max))) and
  all(.tuning.candidates[], .validation.result;
    .candidate.wins + .baseline.wins == 4 and
    .candidate.mean_stones + .baseline.mean_stones == 37 and
    .selection_score == .mean_margin) and
  (.baseline_weights as $b | any(.tuning.candidates[]; .weights == $b and .mean_margin == 0))
' "$tmp/report.json" >/dev/null

# The earlier ablation used both frozen splits. Validation boards must be fresh.
positions=$(dirname "$2")/positions/v1
jq -e --slurpfile tuning "$positions/tuning.json" --slurpfile previous "$positions/held-out.json" '
  [$tuning[0].games[], $previous[0].games[] | .positions.opening.board] as $used |
  all(.validation.openings[]; .board as $board | ($used | index($board)) == null)
' "$tmp/report.json" >/dev/null
"$tuner" "$tmp/config.json" > "$tmp/repeated.json"
cmp "$tmp/report.json" "$tmp/repeated.json"
for invalid in '.grid.vulnerability = []' '.pairs = -2' '.depth = 0' '.grid.largest_capture = [0.5]' '.grid.vulnerability = [1,1]'; do
    jq "$invalid" "$tmp/config.json" > "$tmp/invalid.json"
    if "$tuner" "$tmp/invalid.json"; then exit 1; fi
done
