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
unset MOCK_MATCH_WINDOW_MS MOCK_MOVE_LIMIT_MS MOCK_MOVE_GRACE_MS MOCK_MAX_GAMES MOCK_MAX_MATCHES
unset MOCK_MOVE_FAULTS
unset MOCK_REQUEST_DELAY_MS MOCK_RESPONSE_DELAY_MS MOCK_DELAY_JITTER_MS MOCK_DELAY_SPIKE_PERCENT MOCK_DELAY_SPIKE_MS MOCK_DELAY_SEED
# A client file must never configure the server, even if it contains a server key.
printf "MOCK_MOVE_LIMIT_MS=invalid\n" > .env.client.local
if "$server" --address 0.0.0.0 --port 0; then exit 1; fi
if "$server" --port 65536; then exit 1; fi

start_server() {
    local log
    log=$(mktemp "$tmp/server.XXXXXX")

    "$server" --address 127.0.0.1 --port 0 "$@" > "$log" 2>&1 &
    pid=$!
    for ((i=0; i<100; ++i)); do
        address=$(sed -n 's/^Listening on //p' "$log")
        if [[ $address == 127.0.0.1:* ]] && curl --noproxy '*' -fsS --max-time 1 "http://$address/health" >/dev/null 2>&1; then
            return 0
        fi
        kill -0 "$pid" || { cat "$log"; exit 1; }
        sleep 0.05
    done
    echo "Mock server did not become ready" >&2
    cat "$log" >&2
    return 1
}
if (( $# > 1 )); then
    start_server --test-token integration-token --max-games 1 --move-limit-ms 60000
    TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 "$2" --gtest_filter=TrainingClientTest.*:MatchClientTest.IssuesGamesAndReportsPendingAndCompletedMatch
    kill -TERM "$pid"
    wait "$pid"
    pid=
    start_server --test-token integration-token --move-limit-ms 0 --move-grace-ms 0
    TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 "$2" --gtest_filter=RemoteGameTest.SkipsSearchAndReturnsServerTimeout
    kill -TERM "$pid"
    wait "$pid"
    pid=
fi
start_server --test-token integration-token
if (( $# > 1 )); then
    TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 "$2" --gtest_filter=HttpTransportTest.*
fi
request() {
    local path=$1
    shift
    curl --noproxy '*' --max-time 3 --silent --show-error --output "${response_file:-body}" --write-out '%{http_code} %{content_type}' "$@" "http://$address/$path"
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
[[ $(request me -H "Authorization: Bearer integration-token") == '200 application/json'* ]]
jq -e '.name=="local" and .games==0 and .max_games==1000 and .matches==0 and .max_matches==1 and .levels==[]' body
# Creating a match consumes one match allowance and leaves training usage alone.
token_header="Authorization: Bearer integration-token"
[[ $(request matches -X POST) == '401 application/json'* ]]
[[ $(request matches -X POST -H "$token_header") == '201 application/json'* ]]
match_id=$(jq -r .id body)
jq -e '
    def epoch: split(".")[0] + "Z" | fromdateiso8601;
    def empty_side: {games:0, won:0, lost_on_time:0, stones:0, avg_stones:null};
    (.id | length)>0 and .level==14 and .pairs==50 and .status=="playing" and
    .games=={total:100, issued:0, finished:0, playing:0} and .stones==0 and
    .first==empty_side and .second==empty_side and
    ((.closes_at|epoch)-(.created_at|epoch))==6000 and
    (has("finished_at")|not) and (has("list")|not)' body
[[ $(request matches -X POST -H "$token_header") == '409 application/json'* ]]
jq -e '.error=="match_in_progress"' body
[[ $(request me -H "$token_header") == '200 application/json'* ]]
jq -e '.matches==1 and .games==0' body

# Concurrent requests must claim different pair slots. Each game is playable via /games.
[[ $(request "matches/$match_id") == '401 application/json'* ]]
[[ $(request matches/missing -H "$token_header") == '404 application/json'* ]]
jq -e '.error=="no_match"' body
[[ $(request "matches/$match_id" -H "$token_header") == '200 application/json'* ]]
jq -e --arg id "$match_id" '.id==$id and .list==[] and .games.issued==0' body

next_path="matches/$match_id/next"
[[ $(request "$next_path" -X POST) == '401 application/json'* ]]
[[ $(request matches/missing/next -X POST -H "$token_header") == '404 application/json'* ]]
jq -e '.error=="no_match"' body
response_file=match-a.json request "$next_path" -X POST -H "$token_header" > match-a.status &
first_request=$!
response_file=match-b.json request "$next_path" -X POST -H "$token_header" > match-b.status &
second_request=$!
wait "$first_request"
wait "$second_request"
[[ $(<match-a.status) == '201 application/json'* && $(<match-b.status) == '201 application/json'* ]]
jq -se --arg id "$match_id" '
    ([.[].game.id] | unique | length)==2 and
    ([.[].game.match.pair] | sort)==[0,1] and
    ([.[].match.games.issued] | sort)==[1,2] and
    all(.[]; .game.level==14 and .game.match.id==$id and .match.id==$id)' match-a.json match-b.json
[[ $(request "matches/$match_id" -H "$token_header") == '200 application/json'* ]]
jq -e --slurpfile a match-a.json --slurpfile b match-b.json '
    .games.playing==2 and .list==([$a[0].game,$b[0].game] | sort_by(.match.pair) |
    map({pair:.match.pair,game:.id,you_are,status,stones:null}))' body
game_id=$(jq -r '.game.id' match-a.json)
[[ $(request "games/$game_id" -H "$token_header") == '200 application/json'* ]]
jq -e --slurpfile issued match-a.json '.match==$issued[0].game.match' body
match_move=$(jq -c '{hole:.legal_moves[0],ply}' body)
[[ $(request "games/$game_id/moves" -H "$token_header" -H 'Content-Type: application/json' -d "$match_move") == '200 application/json'* ]]
jq -e --slurpfile issued match-a.json '.match==$issued[0].game.match and .ply==$issued[0].game.ply+2' body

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
cp body before.json
auth=(-H "Authorization: Bearer integration-token")
submit() {
    local payload=$1
    shift
    request "games/$id/moves" "${auth[@]}" -H 'Content-Type: application/json' -d "$payload" "$@"
}
reject() {
    [[ $(submit "$1") == "$2 application/json"* ]]
    jq -e --arg code "$3" '.error == $code' body
}

valid=$(jq -c '{hole:.legal_moves[0],ply}' before.json)
reject '{' 400 bad_json
reject "$(jq -c 'del(.hole)' <<<"$valid")" 400 missing_hole
reject "$(jq -c 'del(.ply)' <<<"$valid")" 400 missing_ply
for hole in -1 37 1.5 '"1"' null; do
    reject "$(jq -c --argjson hole "$hole" '.hole=$hole' <<<"$valid")" 400 bad_hole
done
reject "$(jq -c '.ply="4"' <<<"$valid")" 400 bad_json
reject "$(jq -c '{hole:.moves[0].hole,ply}' before.json)" 400 hole_taken
jq -e --slurpfile before before.json '.legal_moves == $before[0].legal_moves' body
reject "$(jq -c '.ply -= 1' <<<"$valid")" 409 wrong_ply
jq -e --slurpfile created created.json '.game == $created[0]' body
[[ $(request "games/$id" "${auth[@]}") == "200 application/json"* ]]
jq -e --slurpfile before before.json '. == $before[0]' body

# Give each simultaneous request its own output files.
response_file=retry1.json submit "$valid" > retry1.status &
first_retry=$!
response_file=retry2.json submit "$valid" > retry2.status &
second_retry=$!
wait "$first_retry"
wait "$second_retry"
if [[ $(<retry1.status) == "200 application/json"* ]]; then
    accepted=retry1
    duplicate=retry2
else
    accepted=retry2
    duplicate=retry1
fi
[[ $(<"$accepted.status") == "200 application/json"* ]]
[[ $(<"$duplicate.status") == "409 application/json"* ]]
jq -e --slurpfile accepted "$accepted.json" '.error=="wrong_ply" and .game==$accepted[0]' "$duplicate.json"
[[ $(request "games/$id" "${auth[@]}") == "200 application/json"* ]]
jq -e --slurpfile before before.json --slurpfile accepted "$accepted.json" '
    .ply == $before[0].ply + 2 and
    .moves == ($before[0].moves + $accepted[0].last_moves) and
    .board == $accepted[0].board' body
while payload=$(jq -ce 'select(.status=="playing") | {hole:.legal_moves[0],ply}' body); do
    [[ $(request "games/$id/moves" -H "Authorization: Bearer integration-token" -H "Content-Type: application/json" -d "$payload") == "200 application/json"* ]]
    jq -e --argjson move "$payload" '.last_moves[0].hole==$move.hole and .last_moves[0].by=="you" and .ply==$move.ply+(.last_moves|length)' body
done
jq -e '.ply==37 and (.status=="won" or .status=="lost") and .to_move==null and .legal_moves==[]' body
[[ $(request "games/$id" -H "Authorization: Bearer integration-token") == "200 application/json"* ]]
jq -e '(.moves|length)==37 and has("finished_at")' body
cp body finished.json
reject '{"hole":0,"ply":37}' 409 game_over
jq -e --slurpfile finished finished.json '.game.board == $finished[0].board and .game.status == $finished[0].status' body
[[ $(request "games/$id" "${auth[@]}") == "200 application/json"* ]]
jq -e --slurpfile finished finished.json '. == $finished[0]' body
[[ $(request me -H "Authorization: Bearer integration-token") == '200 application/json'* ]]
jq -e --slurpfile finished finished.json '
    $finished[0] as $game |
    ($game.moves | map(select(.by=="you") | .ms)) as $times |
    .games==3 and ([.levels[].games] | add)==3 and
    any(.levels[]; .level==$game.level and .you_are==$game.you_are and
        .[$game.status]==1 and .avg_stones==$game.stones.you and
        .your_moves==($times|length) and .avg_ms==(($times|add)/($times|length)|floor) and
        .max_ms==($times|max))' body
kill -TERM "$pid"
wait "$pid"
pid=

# Use a fresh server with long deadlines so capacity checks are independent of test speed.
MOCK_MAX_MATCHES=0 MOCK_MAX_GAMES=0 start_server --max-games 21 --move-limit-ms 60000
[[ $(request matches -X POST -H "Authorization: Bearer local-test-token") == '403 application/json'* ]]
jq -e '.error=="matches_used_up"' body
create_training_game() {
    request games -H "Authorization: Bearer local-test-token" -H "Content-Type: application/json" -d '{"level":1}'
}
for ((i=0; i<20; ++i)); do
    [[ $(create_training_game) == "201 application/json"* ]]
done
[[ $(create_training_game) == "429 application/json"* ]]
jq -e '.error=="too_many_games"' body
kill -TERM "$pid"
wait "$pid"
pid=

# A zero limit and zero grace make a subsequent HTTP request late without sleeps.
printf 'MOCK_MOVE_LIMIT_MS="invalid"\n' > .env.server
if "$server" --port 0 > invalid.log 2>&1; then exit 1; fi
grep -q "Expected nonnegative milliseconds for MOCK_MOVE_LIMIT_MS" invalid.log
if "$server" --env-file missing.env > missing.log 2>&1; then exit 1; fi
grep -q 'Cannot open env file: missing.env' missing.log
printf '# Timings for this test server\nMOCK_MOVE_LIMIT_MS="0"\nMOCK_MOVE_GRACE_MS=overridden\nMOCK_MAX_GAMES=1\nMOCK_MAX_MATCHES=4\n' > custom.env
MOCK_MOVE_GRACE_MS=invalid start_server --move-grace-ms 0 --env-file custom.env
[[ $(request rules) == "200 application/json"* ]]
jq -e '.move_limit_ms==0 and .move_grace_ms==0' body
auth=(-H "Authorization: Bearer local-test-token")
[[ $(request games "${auth[@]}" -H 'Content-Type: application/json' -d '{"level":1,"side":"first"}') == "201 application/json"* ]]
jq -e '.move_limit_ms==0 and .status=="playing"' body
id=$(jq -r .id body)
valid=$(jq -c '{hole:.legal_moves[0],ply}' body)
[[ $(request me -H "Authorization: Bearer local-test-token") == "200 application/json"* ]]
jq -e '.games==1 and .max_games==1 and .max_matches==4 and .levels==[{
    level:1, you_are:"first", games:1, won:0, lost:0, lost_on_time:1, playing:0,
    avg_stones:0, your_moves:0, avg_ms:null, max_ms:null
}]' body
[[ $(request "games/$id" "${auth[@]}") == "200 application/json"* ]]
jq -e '.status=="lost_on_time" and .ply==4 and .to_move==null and .legal_moves==[] and has("finished_at") and (has("deadline")|not)' body
reject "$valid" 409 lost_on_time
[[ $(create_training_game) == "403 application/json"* ]]
jq -e '.error=="games_used_up"' body

# A recovering client sees an expired game even if it never fetched that game again.
[[ $(request matches -X POST "${auth[@]}") == "201 application/json"* ]]
match_id=$(jq -r .id body)
[[ $(request "matches/$match_id/next" -X POST "${auth[@]}") == "201 application/json"* ]]
game_id=$(jq -r .game.id body)
[[ $(request "matches/$match_id" "${auth[@]}") == "200 application/json"* ]]
jq -e --arg id "$game_id" '
    .list==[{pair:0,game:$id,you_are:"first",status:"lost_on_time",stones:0}] and
    .games.finished==1 and .games.playing==0 and .first.lost_on_time==1' body

kill -TERM "$pid"
wait "$pid"
pid=
printf 'MOCK_MATCH_WINDOW_MS=0\nMOCK_MAX_MATCHES=2\n' > closed.env
start_server --env-file closed.env
[[ $(request matches -X POST "${auth[@]}") == "201 application/json"* ]]
match_id=$(jq -er 'select(.closes_at == .created_at) | .id' body)
# Creating another match also recognizes expiry without polling the first one.
[[ $(request matches -X POST "${auth[@]}") == "201 application/json"* ]]
[[ $(request "matches/$match_id/next" -X POST "${auth[@]}") == "409 application/json"* ]]
jq -e '.error=="match_closed" and .match.status=="finished" and .match.games.issued==0' body
if (( $# > 1 )); then
    TEST_MOCK_URL="http://$address" TEST_CLOSED_MATCH="$match_id" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 \
        "$2" --gtest_filter=MatchClientTest.PreservesClosedMatchState:RemoteMatchTest.ReportsUnissuedGamesAfterTheWindowCloses
fi
[[ $(request "matches/$match_id" "${auth[@]}") == "200 application/json"* ]]
jq -e '.status=="finished" and .list==[] and .stones==0 and has("finished_at")' body

# Delay either leg beyond the turn budget. Even an immediate legal reply then times out.
for direction in REQUEST RESPONSE; do
    kill -TERM "$pid"
    wait "$pid"
    pid=
    printf 'MOCK_%s_DELAY_MS=200\nMOCK_MOVE_LIMIT_MS=100\nMOCK_MOVE_GRACE_MS=0\n' "$direction" > delay.env
    start_server --env-file delay.env
    elapsed=$(curl --noproxy '*' -fsS --max-time 3 -o /dev/null -w '%{time_total}' "http://$address/health")
    awk -v elapsed="$elapsed" 'BEGIN { exit !(elapsed >= 0.19) }'
    [[ $(create_training_game) == "201 application/json"* ]]
    id=$(jq -r .id body)
    move=$(jq -c '{hole:.legal_moves[0],ply}' body)
    [[ $(submit "$move") == "409 application/json"* ]]
    jq -e '.error=="lost_on_time" and .game.status=="lost_on_time"' body
done

kill -TERM "$pid"
wait "$pid"
pid=
printf 'MOCK_MOVE_FAULTS=unavailable,malformed,drop\n' > faults.env
start_server --env-file faults.env
[[ $(create_training_game) == "201 application/json"* ]]
id=$(jq -r .id body)
move=$(jq -c '{hole:.legal_moves[0],ply}' body)
[[ $(submit "$move") == "503 application/json"* ]]
jq -e '.error=="unavailable"' body
[[ $(submit "$move") == "200 application/json"* ]]
if jq -e . body >/dev/null 2>&1; then exit 1; fi
if submit "$move" >/dev/null; then exit 1; fi
[[ $(submit "$move") == "409 application/json"* ]]
jq -e --argjson move "$move" '.error=="wrong_ply" and .game.ply==$move.ply+2 and .game.last_moves[0].hole==$move.hole' body
[[ $(request "games/$id" "${auth[@]}") == "200 application/json"* ]]
jq -e '[.moves[]|select(.by=="you")]|length==1' body
if (( $# > 1 )); then
    TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 \
        "$2" --gtest_filter=RemoteGameTest.PassesTheDeadlineToSearchAndPlaysLegalFallbacks
fi

if (( $# > 1 )); then
    kill -TERM "$pid"
    wait "$pid"
    pid=
    printf 'MOCK_MOVE_FAULTS=unavailable,drop,malformed,unavailable,unavailable\n' > recovery.env
    start_server --env-file recovery.env --test-token integration-token --move-limit-ms 60000
    TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 \
        "$2" --gtest_filter=MoveRecoveryTest.*
    kill -TERM "$pid"
    wait "$pid"
    pid=
    echo MOCK_MAX_MATCHES=2 > scheduler.env
    start_server --test-token integration-token --move-limit-ms 60000 --env-file scheduler.env
    TEST_CHECKPOINT_DIR="$tmp" CLIENT_CONCURRENCY=2 TEST_MOCK_URL="http://$address" no_proxy=127.0.0.1 NO_PROXY=127.0.0.1 \
        "$2" --gtest_filter=GameSchedulerTest.*:RemoteMatchTest.PlaysAllPairsAndReturnsTheServersFinalScore:MatchCheckpointTest.*
fi

if (( $# > 2 )); then
    CLIENT_TOKEN=integration-token no_proxy=127.0.0.1 CLIENT_LOG_DIR=train-logs "$3" \
        --url "http://$address" --level 13 --side second --player random \
        --games 4 --concurrency 2 > train.json
    jq -e '.games == 4 and (.won + .lost + .lost_on_time == 4)' train.json
    [[ $(request me -H 'Authorization: Bearer integration-token') == "200 application/json"* ]]
    jq -e 'any(.levels[]; .level == 13 and .you_are == "second" and .games == 4)' body
    if "$3" --level 14; then exit 1; fi
fi
