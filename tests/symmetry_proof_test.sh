#!/usr/bin/env bash
set -euo pipefail

bench=$1
# Exhausting the final three placements after each candidate gives margins -5, +1, -1, -3.
board=.xxox.xooxxoo.oxxoooxoxxxoox.xxxoooxo
assert_outcomes() {
    jq -e '(.results | map(.raw.status)) == ["loss", "win", "loss", "loss"] and
           all(.results[]; .raw.status == .canonical.status and
               .raw.nodes > 0 and .canonical.nodes > 0)' >/dev/null
}
"$bench" 1000 1 "$board" 0 5 13 28 | assert_outcomes
# Rotate board and candidates together through 180 degrees.
"$bench" 1000 1 "$(rev <<< "$board")" 36 31 23 8 | assert_outcomes

"$bench" 0 1 "$board" 5 | jq -e 'all(.results[]; .raw.status == "unknown" and .canonical.status == "unknown")' >/dev/null
if "$bench" 1000 1 "$board" 1 >/dev/null 2>&1; then
    echo "Expected an occupied candidate hole to be rejected" >&2
    exit 1
fi
