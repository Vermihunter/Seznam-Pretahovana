#!/usr/bin/env bash
# Run from any directory. Standard output is the complete JSON experiment report.
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

current=1ba137960d9fbcf87a7a713677cdc48db4025c8c
before_pool=52da6f28a3740683fadc7562dc8723d219bca682
after_pool=422007d4467a03ace384eef936eaa3ce4e8cf46b
compiler=${CXX:-c++}
flags=(-std=c++23 -O3 -DNDEBUG)
# Use the original benchmark driver with the archived flat header layout.
git archive 3d7b9b8ee5056b4102622686ee6aa86c0cf69ee1 benchmarks/mcts_match.cpp benchmarks/evaluation_match.hpp | tar -x -C "$work"
for rev in "$current" "$before_pool" "$after_pool"; do
    src="$work/$rev"
    mkdir "$src"
    git archive "$rev" include src/config/mcts_config.cpp src/core/mcts_options.cpp | tar -x -C "$src"
    "$compiler" "${flags[@]}" -I"$src/include" '-DMCTS_DEFAULT_CONFIG_FILE="config/mcts.json"' \
        "$work/benchmarks/mcts_match.cpp" "$src/src/config/mcts_config.cpp" "$src/src/core/mcts_options.cpp" -o "$src/match"
done

base='{"uct_exploration":1.4142135623730951,"rollout":"uniform_random","reuse":true,
       "seed":42,"simulation_limit":10000,"endgame_empties":0,"move_ms":30,"pairs":10}'
match() {
    local rev=$1 name=$2 split=$3 config=$4
    echo "Playing $split: $name" >&2
    jq -n --argjson base "$base" --argjson config "$config" '$base + $config' > "$work/config.json"
    "$work/$rev/match" "$work/config.json" "benchmarks/positions/v1/$split.json" |
        jq -c --arg name "$name" --arg rev "$rev" '. + {name:$name, revision:$rev}'
}

# Vary one factor at a time. Earlier entries win ties on the tuning score.
{
    match "$current" reference tuning '{}'
    match "$current" capture_gain tuning '{"rollout":"capture_gain"}'
    match "$current" low_exploration tuning '{"uct_exploration":0.7}'
    match "$current" high_exploration tuning '{"uct_exploration":2.0}'
    match "$current" fresh_tree tuning '{"reuse":false}'
    match "$current" exact_six tuning '{"endgame_empties":6}'
} > "$work/tuning.jsonl"
winner=$(jq -sc 'reduce .[] as $r (null; if . == null or $r.selection_score > .selection_score then $r else . end)' "$work/tuning.jsonl")

# These adjacent commits isolate the allocation changes in #173. Both use the reference settings.
{
    match "$before_pool" before_pool tuning '{}'
    match "$after_pool" after_pool tuning '{}'
} > "$work/allocation.jsonl"
match "$current" "$(jq -r '.name' <<< "$winner")" held-out \
    "$(jq -c '.config + {pairs:20}' <<< "$winner")" > "$work/validation.json"

jq -n --slurpfile tuning "$work/tuning.jsonl" --slurpfile allocation "$work/allocation.jsonl" \
    --slurpfile validation "$work/validation.json" --arg compiler "$("$compiler" -dumpfullversion)" \
    --arg flags "${flags[*]}" --arg cpu "$(awk -F': ' '/model name/ {print $2; exit}' /proc/cpuinfo)" \
    '{fixture:"positions/v1",workers:1,compiler:$compiler,flags:$flags,cpu:$cpu,
      opponent:{material:1,vulnerability:1,max_depth:4,endgame_empties:0,table_bytes:1048576},
      tuning:$tuning,allocation:$allocation,validation:$validation[0]}'
