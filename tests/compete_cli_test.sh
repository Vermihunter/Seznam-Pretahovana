#!/usr/bin/env bash
set -euo pipefail

server=$1
compete=$2
tmp=$(mktemp -d)
cd "$tmp"
export CLIENT_TOKEN=integration-token no_proxy=127.0.0.1
coproc MOCK { MOCK_MAX_MATCHES=1 exec "$server" --env-file /dev/null --address 127.0.0.1 \
    --port 0 --test-token "$CLIENT_TOKEN" --move-limit-ms 60000; }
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
if "$compete" start 2>error; then exit 1; fi
grep -q -- '--confirm-start' error
[[ $(matches_used) == 0 ]]

"$compete" start --confirm-start --checkpoint saved.json --player greedy --concurrency 4 >score.json
id=$(jq -er .match_id saved.json)
jq -e --arg id "$id" '.match_id == $id and .status == "finished" and .games.finished == 100
    and .stones == (.first.stones + .second.stones)' score.json

"$compete" resume "$id" --url "$CLIENT_BASE_URL" --player random >resumed.json
cmp score.json resumed.json
[[ $(matches_used) == 1 ]]
if "$compete" start --confirm-start --checkpoint another.json 2>error; then exit 1; fi
grep -q 'Match allowance exhausted' error
[[ ! -e another.json ]]
