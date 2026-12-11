#!/usr/bin/env bash
set -euo pipefail

tournament=$1
train=$2
compete=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export CLIENT_BASE_URL=http://127.0.0.1:1 CLIENT_TOKEN=offline-test

# The project default must also work outside the repository.
"$tournament" --player-a mcts --node-limit 5 --games 2 > default.json
jq -e '.config.a.type == "mcts" and (.games | length == 2) and
       all(.games[]; .illegal_move_by == null and .timed_out_by == null)' default.json
jq -e 'all(.games[]; .first_player as $first | all(.moves[];
    if ((.side == "first") == ($first == "a")) then
        .thinking_ns >= 0 and (.mcts | .tree_nodes <= 5 and .max_depth >= 1 and
        .completed_simulations > 0 and .completed_simulations == (.root_visits | add))
    else (has("mcts") | not) end))' default.json

echo '{"uct_exploration":0.5,"simulation_limit":3,"seed":97,"rollout":"capture_gain","endgame_empties":3}' > custom.json
"$tournament" --player-b mcts --games 4 --threads 2 --mcts-config custom.json > custom-run.json
jq -e '.config.b.seed == 97 and (.games | length == 4) and
       all(.games[]; .illegal_move_by == null and .timed_out_by == null)' custom-run.json
jq -e 'all(.games[]; [.moves[].mcts.endgame | select(. != null)] |
    length > 0 and all(.[]; .completed_depth >= 1 and .completed_depth <= 3 and
    .nodes_visited > 0 and (.exact_reward | type == "number" and . >= -1 and . <= 1)))' custom-run.json

# A bad setting must fail before either remote client tries to connect.
echo '{"uct_exploration":0.5,"simulation_limit":0,"seed":97,"rollout":"uniform_random"}' > bad.json
reject_config() {
    if "$@" --mcts-config bad.json >out 2>error; then return 1; fi
    grep -Fq 'MCTS simulation limit must be positive' error
}
reject_config "$tournament" --player-a mcts
reject_config "$train" --player mcts
reject_config "$compete" start --confirm-start --player mcts

server=$4
export no_proxy=127.0.0.1 NO_PROXY=127.0.0.1
coproc MOCK { exec "$server" --env-file /dev/null --address 127.0.0.1 --port 0 \
    --test-token "$CLIENT_TOKEN" --move-limit-ms 60000; }
pid=$MOCK_PID
cleanup() {
    kill "$pid" 2>/dev/null || true
    wait "$pid" || true
    rm -rf "$tmp"
}
trap cleanup EXIT
read -r -t 10 greeting <&"${MOCK[0]}"
[[ $greeting =~ ^Listening\ on\ (127\.0\.0\.1:[0-9]+)$ ]]
export CLIENT_BASE_URL="http://${BASH_REMATCH[1]}"
CLIENT_LOG_DIR=training-logs "$train" --player mcts --games 2 --concurrency 2 --node-limit 5 > training.json
jq -e '.games == 2 and .won + .lost == 2' training.json
jq -se '[.[] | select(.event == "move_chosen")] | length > 0 and all(.[];
    .search_us >= 0 and .nodes_visited == .mcts.tree_nodes and
    (.mcts.root_visits | length) == 37 and .mcts.completed_simulations == (.mcts.root_visits | add))' training-logs/*.jsonl
"$compete" start --confirm-start --player mcts --mcts-config custom.json --concurrency 4 > score.json
jq -e '.status == "finished" and .games.finished == 100
       and .first.lost_on_time == 0 and .second.lost_on_time == 0' score.json
