#!/usr/bin/env bash
set -euo pipefail
tournament=$1 train=$2 compete=$3 generate=$4 pretrain=$5
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 CLIENT_BASE_URL=http://127.0.0.1:1 CLIENT_TOKEN=offline-test
reject() {
    local expected=$1
    shift
    if "$@" >out 2>error; then return 1; fi
    grep -Fq -- "$expected" error
}
reject 'requires --model' "$train" --player neural-value
reject 'requires --model' "$compete" start --confirm-start --player neural-policy
reject 'requires neural-alphabeta' "$tournament" --player-a neural-mcts --policy-ordering on
"$generate" --output teacher --teacher alphabeta --max-depth 1 --endgame-empties 0 --games 4 >/dev/null
"$pretrain" --dataset teacher --output model --device cpu --validation-percent 25 --epochs 1 --hidden-width 8 --hidden-depth 1 >/dev/null
for pair in 'neural-policy neural-mcts' 'neural-alphabeta neural-value'; do
    read -r a b <<< "$pair"
    extra=()
    if [[ $a == neural-alphabeta ]]; then extra=(--policy-ordering on); fi
    "$tournament" --model model/best.pt --device cpu --player-a "$a" --player-b "$b" --games 4 \
        --threads 2 --max-depth 2 --node-limit 5 "${extra[@]}" --output games.json
    jq -e --arg a "$a" --arg b "$b" '.config.a.type == $a and .config.b.type == $b and
        .config.a.model.device == "cpu" and (.config.a.model.id | length > 0) and
        .config.b.model == .config.a.model and (.games | length == 4) and
        .games[0].initial_board == .games[1].initial_board and
        all(.games[]; .illegal_move_by == null and .timed_out_by == null) and
        (if $a == "neural-alphabeta" then .config.a.policy_ordering and .config.a.max_depth == 2
         else .config.b.simulation_limit > 0 and .config.b.node_limit == 5 end)' games.json >/dev/null
done
