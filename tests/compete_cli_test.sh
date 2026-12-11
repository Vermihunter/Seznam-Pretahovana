#!/usr/bin/env bash
set -euo pipefail

server=$1
compete=$2
train=$3
verify_match=$(cd "$(dirname "$0")" && pwd)/verify_competition_match.mjs
concurrency=4
tmp=$(mktemp -d)
cd "$tmp"
export CLIENT_TOKEN=integration-token no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 CLIENT_SUBMIT_RESERVE_MS=250 CLIENT_LOG_DIR=logs
coproc MOCK { MOCK_MAX_MATCHES=1 MOCK_REQUEST_DELAY_MS=2 exec "$server" --env-file /dev/null --address 127.0.0.1 \
    --port 0 --test-token "$CLIENT_TOKEN" --max-games 2 --move-limit-ms "${TEST_MOVE_LIMIT_MS:-3000}" --move-grace-ms 0; }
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

matches_used() {
    curl -fsS -H "Authorization: Bearer $CLIENT_TOKEN" "$CLIENT_BASE_URL/me" | jq -r .matches
}
if "$train" --games 3 --concurrency 2 2>error; then exit 1; fi
curl -fsS -H "Authorization: Bearer $CLIENT_TOKEN" "$CLIENT_BASE_URL/me" | jq -e '.games == 0'
grep -q 'requested 3, available 2' error
"$train" --games 2 --concurrency 2 --player alpha-beta --max-depth 2 --node-limit 1000 >training.json
jq -e '.games == 2 and .won + .lost == 2 and .lost_on_time == 0' training.json
if "$train" --games 1 2>error; then exit 1; fi
grep -q 'requested 1, available 0' error

if "$compete" start 2>error; then exit 1; fi
grep -q -- '--confirm-start' error
[[ $(matches_used) == 0 ]]

"$compete" start --confirm-start --checkpoint saved.json --player greedy --concurrency "$concurrency" >score.json
id=$(jq -er .match_id saved.json)
jq -e --arg id "$id" '.match_id == $id and .status == "finished" and .games.finished == 100
    and .stones == (.first.stones + .second.stones)' score.json

node "$verify_match" score.json "$concurrency"

"$compete" resume "$id" --url "$CLIENT_BASE_URL" --player random >resumed.json
cmp score.json resumed.json
curl -fsS -H "Authorization: Bearer $CLIENT_TOKEN" "$CLIENT_BASE_URL/me" |
    jq -e '.matches == 1 and .games == 2 and .max_games == 2'
if "$compete" start --confirm-start --checkpoint another.json 2>error; then exit 1; fi
grep -q 'Match allowance exhausted' error
[[ ! -e another.json ]]
