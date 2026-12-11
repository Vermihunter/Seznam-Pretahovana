#!/usr/bin/env bash
set -euo pipefail

benchmark=$1
"$benchmark" --device cpu --batch-size 3 --warmup 0 --repetitions 4 --seed 17 | jq -e '
  .device == "cpu" and .batch_size == 3 and .warmup == 0 and
  .repetitions == 4 and .seed == 17 and .model_id == "untrained-default" and
  .architecture == {holes: 37, hidden_width: 128, hidden_depth: 3} and
  (.build.compiler | length > 0) and
  (.latency_ms | .p50 > 0 and .p50 <= .p95 and .p95 <= .p99 and .p99 <= .max) and
  ((.positions_per_second * .latency_ms.mean / 1000 - .batch_size) | fabs < 0.000001)
'
for args in '--batch-size 0' '--repetitions 0' '--warmup -1' '--seed 3x' '--device unknown' '--model'; do
    read -ra invalid <<< "$args"
    if "$benchmark" "${invalid[@]}"; then exit 1; fi
done
if "$benchmark" --model /nonexistent/pretahovana-model.ptc; then exit 1; fi
