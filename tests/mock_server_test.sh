#!/usr/bin/env bash
set -eu
server=$1
rules_fixture=$(cd "$(dirname "$0")" && pwd)/fixtures/protocol/rules.json
tmp=$(mktemp -d)
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" || true; fi
    rm -rf "$tmp"
}
trap cleanup EXIT
cd "$tmp"
if "$server" --address 0.0.0.0 --port 0; then exit 1; fi
if "$server" --port 65536; then exit 1; fi

"$server" --address 127.0.0.1 --port 0 --test-token integration-token > server.log 2>&1 &
pid=$!
for ((i=0; i<100; ++i)); do
    address=$(sed -n 's/^Listening on //p' server.log)
    [[ -n $address ]] && break
    kill -0 "$pid" || { cat server.log; exit 1; }
    sleep 0.05
done
[[ $address == 127.0.0.1:* ]]
request() {
    local path=$1
    shift
    curl --noproxy '*' --max-time 3 --silent --show-error --output body --write-out '%{http_code} %{content_type}' "$@" "http://$address/$path"
}
[[ $(request health) == '200 application/json'* ]]
jq -e '.status == "ok"' body
[[ $(request rules) == "200 application/json"* ]]
jq -e --slurpfile official "$rules_fixture" '. == $official[0]' body
for path in "" openapi.json; do
    [[ $(request "$path") == "404 application/json"* ]]
done
for path in games matches me; do
    [[ $(request "$path") == "401 application/json"* ]]
    jq -e '.error == "unauthorized"' body
done
for auth in "Bearer local-test-token" "Basic integration-token" "Bearer"; do
    [[ $(request games -H "Authorization: $auth") == "401 application/json"* ]]
done
[[ $(request missing -H "Authorization: bearer integration-token") == '404 application/json'* ]]
jq -e '.error == "not_found"' body
for side in first second random; do
    payload=$(jq -nc --arg side "$side" '{level:13,side:$side}')
    [[ $(request games -H "Authorization: Bearer integration-token" -H 'Content-Type: application/json' -d "$payload") == "201 application/json"* ]]
    jq -e --arg side "$side" '(.you_are == $side or $side == "random") and .level == 13 and .status == "playing" and .to_move == "you" and (.board|length)==37 and (.legal_moves|length)==37-.ply and ([.last_moves[]|select(.by=="opening")]|length)==4 and ([.last_moves[].hole]|unique|length)==.ply and (if .you_are=="first" then .ply==4 and .last_moves[0].stone=="x" else .ply==5 and .last_moves[0].stone=="o" and .last_moves[4].by=="owl" end)' body
    cp body created.json
    id=$(jq -r .id created.json)
    [[ $(request "games/$id" -H "Authorization: Bearer integration-token") == "200 application/json"* ]]
    jq -e --slurpfile created created.json 'del(.moves,.think_ms,.created_at) == $created[0] and .moves == .last_moves and .think_ms == {"total":0,"max":0} and (.created_at | endswith("Z"))' body
done
[[ $(request games -H "Authorization: Bearer integration-token" -H 'Content-Type: application/json' -d '{"level":14}') == "400 application/json"* ]]
jq -e '.error=="bad_level"' body
[[ $(request games/absent -H "Authorization: Bearer integration-token") == "404 application/json"* ]]
jq -e '.error == "no_game"' body
# Play the last created game to completion using legal holes from each response.
[[ $(request "games/$id" -H "Authorization: Bearer integration-token") == "200 application/json"* ]]
while payload=$(jq -ce 'select(.status=="playing") | {hole:.legal_moves[0],ply}' body); do
    [[ $(request "games/$id/moves" -H "Authorization: Bearer integration-token" -H "Content-Type: application/json" -d "$payload") == "200 application/json"* ]]
    jq -e --argjson move "$payload" '.last_moves[0].hole==$move.hole and .last_moves[0].by=="you" and .ply==$move.ply+(.last_moves|length)' body
done
jq -e '.ply==37 and (.status=="won" or .status=="lost") and .to_move==null and .legal_moves==[]' body
[[ $(request "games/$id" -H "Authorization: Bearer integration-token") == "200 application/json"* ]]
jq -e '(.moves|length)==37 and has("finished_at")' body
kill -TERM "$pid"
wait "$pid"
pid=
