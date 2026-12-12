#!/usr/bin/env bash
set -euo pipefail
binary=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1

cat > small.json <<'JSON'
{
  "self_play": {"games": 1, "simulations": 3, "node_limit": 8},
  "training": {"steps": 1, "batch_size": 4},
  "evaluation": {"pairs": 1, "simulations": 3, "node_limit": 8}
}
JSON
"$binary" --output trial --random --replay elsewhere/buffer --config small.json > first.json
jq -e '.iterations | length == 1 and .[0].outcome == "inconclusive" and .[0].replay_positions == 33' first.json
test -s trial/run/iteration-1/games/0.cbor
test -s elsewhere/buffer/replay.json
test -s "$(jq -r '.champion' first.json)"
test -s "$(jq -r '.iterations[0].report' first.json)"

# Sentinel mtimes expose even a deterministic rewrite of an already-published stage.
artifacts=(trial/run/initial.pt trial/run/iteration-1/{games/0.cbor,generated.json,candidate.pt,trained.json,evaluated.json})
touch -t 200101010000 "${artifacts[@]}"
stamps=$(stat -c '%Y' "${artifacts[@]}")
mv small.json moved.json
"$binary" --output trial --resume > replayed.json
diff first.json replayed.json
"$binary" --output trial --resume --iterations 2 > extended.json
test "$stamps" = "$(stat -c '%Y' "${artifacts[@]}")"
jq -e '.iterations | length == 2 and .[1].replay_positions == 66' extended.json
"$binary" --output trial --resume > again.json
diff extended.json again.json

# A separate experiment can start from the previous candidate and exclude its upstream data.
cp trial/run/iteration-1/candidate.pt start.pt
"$binary" --initial start.pt --output warm --config moved.json \
    --dataset trial/run/iteration-2/games --exclude-dataset trial/run/iteration-1/games > warm.json
cmp start.pt warm/run/initial.pt
rm start.pt
"$binary" --output warm --resume > warm-resume.json
diff warm.json warm-resume.json

# Reproduce the on-disk boundary after training and before evaluation publication.
rm warm/run/iteration-1/evaluated.json
touch -t 200101010000 warm/run/iteration-1/candidate.pt warm/run/iteration-1/games/0.cbor
before=$(stat -c '%Y' warm/run/iteration-1/{candidate.pt,games/0.cbor})
"$binary" --output warm --resume > recovered.json
test "$before" = "$(stat -c '%Y' warm/run/iteration-1/{candidate.pt,games/0.cbor})"
diff warm.json recovered.json
jq -e '.excluded_openings | length == 1' warm/experiment.json

reject() {
    if "$binary" "$@" >/dev/null 2>error; then
        echo "Unexpected success for $*" >&2
        exit 1
    fi
    test -s error
}
reject --output trial --random
reject --output bad --resume
reject --output trial --resume --iterations 1
reject --output trial --resume --config moved.json
reject --output bad --random --initial trial/run/initial.pt
reject --output other --random --replay elsewhere/buffer
echo '{"training":{"stepz":1}}' > typo.json
reject --output bad --random --config typo.json
echo '{"self_play":{"games":-2}}' > invalid.json
reject --output bad --random --config invalid.json
test ! -e bad/experiment.json
