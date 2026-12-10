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
kill -TERM "$pid"
wait "$pid"
pid=
