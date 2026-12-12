#!/usr/bin/env bash
set -euo pipefail

generate=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"

"$generate" --help | grep -q -- '--teacher'
cat > mcts.json <<'JSON'
{"uct_exploration":1.25,"simulation_limit":100,"seed":7,"rollout":"capture_gain","endgame_empties":0}
JSON
run=(--output mcts --games 3 --seed 19 --mcts-config mcts.json --simulations 16 --node-limit 100 --sample-visits)
"$generate" "${run[@]}" --threads 2 >summary.json 2>progress
jq -e '.games == 3 and .generated == 3 and .resumed == 0 and .samples == 99' summary.json
grep -q '3/3' progress
jq -e '.version == 2 and .holes == 37 and ([.shards[].game_id] == [0,1,2]) and all(.shards[]; .samples == 33)' mcts/manifest.json
jq -e '.seed == 19 and .budget.simulations == 16 and .budget.nodes == 100 and
       (.teacher | contains("capture_gain") and contains("sample_visits"))' mcts/generation.json
"$generate" "${run[@]}" --threads 1 >summary.json
jq -e '.generated == 0 and .resumed == 3 and .samples == 99' summary.json

"$generate" --teacher alphabeta --output alpha --max-depth 1 --move-time-ms 1000 >summary.json
jq -e '.generated == 1 and .samples == 33' summary.json
jq -e '.budget.depth == 1 and .budget.move_time_ms == 1000 and .budget.simulations == null' alpha/generation.json

reject() {
    if "$generate" "$@" >stdout 2>stderr; then
        echo "Unexpected success for $*" >&2
        exit 1
    fi
    test -s stderr
}
"$generate" --output scheduled --temperature 1.5 --greedy-from-ply 12 --simulations 8 >summary.json
jq -e '.samples == 33' summary.json
jq -e '.teacher | contains("temperature=1.5 greedy_from_ply=12")' scheduled/generation.json
reject --output scheduled --temperature 1.5 --greedy-from-ply 13 --simulations 8
reject --output invalid --teacher alphabeta --greedy-from-ply 12
reject --output invalid --temperature -1
reject --output invalid --temperature nan
reject --output invalid --temperature inf
reject --output invalid --greedy-from-ply -1
reject --games 1
reject --output invalid --teacher unknown
reject --output invalid --teacher alphabeta --simulations 16
reject --output invalid --max-depth 2
reject --output invalid --games -1
reject --output invalid --threads 0
reject --output invalid --seed 4294967296
reject --output mcts --games 3 --simulations 17
test ! -e invalid
