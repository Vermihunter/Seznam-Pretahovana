#!/usr/bin/env bash
set -eu
server=$1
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

"$server" --address 127.0.0.1 --port 0 > server.log 2>&1 &
pid=$!
for ((i=0; i<100; ++i)); do
    address=$(sed -n 's/^Listening on //p' server.log)
    [[ -n $address ]] && break
    kill -0 "$pid" || { cat server.log; exit 1; }
    sleep 0.05
done
[[ $address == 127.0.0.1:* ]]
request() {
    curl --noproxy '*' --max-time 3 --silent --show-error --output body --write-out '%{http_code} %{content_type}' "http://$address/$1"
}
[[ $(request health) == '200 application/json'* ]]
jq -e '.status == "ok"' body
[[ $(request missing) == '404 application/json'* ]]
jq -e '.error == "not_found"' body
kill -TERM "$pid"
wait "$pid"
pid=
