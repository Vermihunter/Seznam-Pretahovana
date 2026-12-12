#!/usr/bin/env bash
set -euo pipefail

generate=$1 train=$2 play=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1

"$generate" --output teacher --teacher alphabeta --max-depth 1 --games 4 >/dev/null
mkdir a b
fit=(--dataset teacher --epochs 1 --hidden-width 8 --hidden-depth 1 --validation-percent 25 --device cpu)
"$train" "${fit[@]}" --output a/model --seed 19 >/dev/null
"$train" "${fit[@]}" --output b/model --seed 23 >/dev/null

run=(--games 4 --simulations 8 --device cpu --seed 19 --root-alpha 0.4 --root-fraction 0.25 --greedy-from-ply 12)
cksum=$(sha256sum a/model/best.pt)
"$play" --model a/model/best.pt --output games "${run[@]}" --threads 2 >summary.json
jq -e '.model == "model/epoch-1" and .generated == 4 and .samples == 132' summary.json
jq -e '.seed == 19 and .budget.simulations == 8 and .model == "model/epoch-1"' games/generation.json
jq -e '(.shards | length) == 4 and all(.shards[]; .samples == 33)' games/manifest.json
test "$(sha256sum a/model/best.pt)" = "$cksum"

# Resume after two durable game checkpoints, then compare every shard to the original run.
mkdir -p interrupted/.games
cp games/generation.json interrupted/
for id in 0 1; do
    mkdir "interrupted/.games/$id"
    cp "games/$id.cbor" "interrupted/.games/$id/"
    jq --argjson id "$id" '.shards |= map(select(.game_id == $id))' games/manifest.json >"interrupted/.games/$id/manifest.json"
done
if "$play" --model b/model/best.pt --output interrupted "${run[@]}" >stdout 2>stderr; then
    echo "Resumed with different weights under the same model ID" >&2
    exit 1
fi
grep -q 'different generation settings' stderr
"$play" --model a/model/best.pt --output interrupted "${run[@]}" >summary.json
jq -e '.generated == 2 and .resumed == 2' summary.json
diff -r games interrupted

# Verify that the existing trainer consumes the finalized dataset directly.
"$train" --dataset games --epochs 1 --validation-percent 25 --device cpu --output candidate >fit.json
jq -e '.history[0].training.samples == 99 and .history[0].validation.samples == 33' fit.json
