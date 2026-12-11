#!/usr/bin/env bash
# Run from the repository root. Write the compact comparison to stdout.
set -euo pipefail
binary=${1:?expected neural-tournament binary}
model=${2:?expected model checkpoint}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
for player in neural-policy neural-value neural-alphabeta neural-mcts; do
    for opponent in mcts alpha-beta; do
        "$binary" --model "$model" --device cpu --player-a "$player" --player-b "$opponent" \
            --mcts-config config/mcts.json --max-depth 6 --endgame-empties 0 \
            --move-time-ms 100 --threads 1 --games 8 --seed 7000 --output "$work/game.json"
        jq -e 'all(.games[]; .illegal_move_by == null)' "$work/game.json" >/dev/null
        jq 'def latency($player):
                [.games[] | .first_player as $first | .moves[] |
                 select((.side == "first") == ($player == $first)) | .thinking_ns / 1000000] |
                if length > 0 then add / length else null end;
            {config, statistics, mean_move_ms: {a: latency("a"), b: latency("b")}}' \
            "$work/game.json" > "$work/$player-vs-$opponent.json"
    done
done
digest=$(sha256sum -- "$model")
# The run uses the default unlimited node budget. Encode it explicitly for JSON readers
# that round the uint64 maximum to a floating-point number.
jq -s --arg sha "${digest%% *}" 'map((.config.a.node_limit, .config.b.node_limit) = null) |
    {checkpoint_sha256: $sha, cpu_threads: 1, matchups: .}' "$work"/*-vs-*.json
