#!/usr/bin/env bash
set -euo pipefail

generate=$1 train=$2 benchmark=$3 device=${4:-cpu}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
"$generate" --output teacher --teacher alphabeta --max-depth 1 --endgame-empties 0 --games 4 >/dev/null
"$train" --help | grep -q -- "--resume"
options=(--dataset teacher --device "$device" --seed 19 --batch-size 16 --hidden-width 8 --hidden-depth 1
         --learning-rate 0.002 --weight-decay 0.02 --validation-percent 25)
"$train" "${options[@]}" --output full --epochs 3 >full.json
"$train" "${options[@]}" --output staged --epochs 1 >first.json
rm staged/best.pt  # Resume can reconstruct the standalone export from training.pt.
"$train" --output staged --resume >recovered.json
diff first.json recovered.json
test -s staged/best.pt
"$train" --output staged --resume --epochs 3 >resumed.json
jq -e '.epoch == 3 and .step == 21 and .best_epoch >= 1 and
       .history[2].validation.samples == 33 and .history[2].training.samples == 99' resumed.json
diff <(jq -S '{history,step,best_epoch}' full.json) <(jq -S '{history,step,best_epoch}' resumed.json)
"$benchmark" --device "$device" --model staged/best.pt --warmup 0 --repetitions 1 >bench.json
jq -e '.architecture.hidden_width == 8 and .architecture.hidden_depth == 1' bench.json

"$train" --dataset teacher --output warm --warm-start staged/best.pt --validation-percent 25 --epochs 1 --device "$device" >warm.json
jq -e '.epoch == 1 and .step == 2' warm.json
reject() {
    if "$train" "$@" >/dev/null 2>error; then
        echo "Unexpected success for $*" >&2
        exit 1
    fi
    test -s error
}
# Keep the separate-token grammar and its diagnostics across parser updates.
reject --seed 1 --seed 2
grep -Fxq 'Duplicate --seed' error
reject --seed --output
grep -Fxq 'Missing value for --seed' error
reject --seed=1 value
grep -Fxq 'Unknown option --seed=1' error
reject --learning-rate nan --seed
grep -Fxq 'Invalid number for --learning-rate' error

# Repeated datasets reach the checkpoint rule after parsing both paths.
reject --resume --output staged --dataset teacher --dataset teacher
grep -Fxq 'Resume restores --dataset from the checkpoint' error

reject "${options[@]}" --output full
reject --output staged --resume --learning-rate 0.5
reject --output wrong --warm-start staged/best.pt --dataset teacher --hidden-width 32
mv teacher teacher-moved
reject --output staged --resume --epochs 4
