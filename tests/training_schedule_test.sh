#!/usr/bin/env bash
set -euo pipefail

server=$1
train=$2
tmp=$(mktemp -d)
cd "$tmp"
export CLIENT_TOKEN=schedule-test no_proxy=127.0.0.1 NO_PROXY=127.0.0.1
coproc MOCK { exec "$server" --env-file /dev/null --address 127.0.0.1 --port 0 \
    --test-token "$CLIENT_TOKEN" --max-games 57 --move-limit-ms 60000; }
pid=$MOCK_PID
cleanup() {
    kill "$pid" 2>/dev/null || true
    wait "$pid" || true
    rm -r "$tmp"
}
trap cleanup EXIT
read -r -t 10 greeting <&"${MOCK[0]}"
[[ $greeting =~ ^Listening\ on\ (127\.0\.0\.1:[0-9]+)$ ]]
export CLIENT_BASE_URL="http://${BASH_REMATCH[1]}"

if "$train" --side first --level all 2>error; then exit 1; fi
grep -q -- '--level all assigns both sides' error
"$train" --level all --games 29 --concurrency 4 --player alpha-beta-vulnerability --max-depth 2 >summary.json
jq -e '.games == 29 and .won + .lost == 29 and .lost_on_time == 0' summary.json
curl -fsS -H "Authorization: Bearer $CLIENT_TOKEN" "$CLIENT_BASE_URL/me" | jq -e '
  .games == 29 and .matches == 0 and
  ([.levels[] | {level, you_are, games}] | sort) ==
  ([range(1;14) as $level | ("first","second") as $side |
    {level:$level, you_are:$side, games:
      (if ($level == 1 or $level == 3) and $side == "first" then 2
       elif $level == 2 and $side == "second" then 2 else 1 end)}] | sort)'

# Compare a fresh manual run with its own turn log, after the account already played 29 games.
for side in first second; do
    CLIENT_LOG_DIR="manual-$side" "$train" --level 3 --side "$side" --games 1 \
        --player alpha-beta-vulnerability >"manual-$side.json"
    jq -se --arg side "$side" 'any(.[]; .event == "game_started" and .level == 3 and
        .player == "alpha-beta-vulnerability" and .you_are == $side)' "manual-$side"/*.jsonl
    jq -s '[.[] | select(.event == "turn_resolved") | .latency_us]' "manual-$side"/*.jsonl >latencies.json
    jq -e --arg side "$side" --slurpfile us latencies.json '
        . as $run | .games == 1 and (.levels | length) == 1 and
        (.levels[0] | .level == 3 and .you_are == $side and .games == 1 and
         .won + .lost + .lost_on_time == 1 and .mean_stones == $run.mean_stones and
         .submissions == ($us[0] | length) and
         ((.avg_move_latency_ms - ($us[0] | add / length / 1000)) | fabs) < 0.000001)' "manual-$side.json"
done

"$train" --level all --games 26 --concurrency 4 --player alpha-beta-vulnerability >sweep.json
jq -e '
  .games == 26 and
  ([.levels[] | [.level, .you_are]] == [range(1;14) as $l | ["first","second"][] | [$l,.]]) and
  all(.levels[]; .games == 1 and .won + .lost + .lost_on_time == 1 and
      .mean_stones >= 0 and .mean_stones <= 37 and .avg_move_latency_ms >= 0) and
  ([.levels[].mean_stones] | add / 26) == .mean_stones' sweep.json
