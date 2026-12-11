#!/usr/bin/env bash
set -eu
script=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
git init -q
git config user.name Test
git config user.email test@example.invalid
echo original > player
git add player
GIT_COMMITTER_DATE=2025-03-01T14:15:16+02:00 git commit -qm first
sha=$(git rev-parse HEAD)
expected="20250301T121516Z_$sha"
bash "$script" "$tmp" "$expected"
if bash "$script" "$tmp" "stale-build"; then exit 1; fi
stamp=$(bash "$script" "$tmp")
[[ $stamp == "20250301T121516Z_$sha" ]]

echo changed > player
if bash "$script" "$tmp" "$expected"; then exit 1; fi
[[ -z $(bash "$script" "$tmp") ]]
git add player
[[ -z $(bash "$script" "$tmp") ]]
git restore --staged --worktree player
touch new-player
[[ -z $(bash "$script" "$tmp") ]]
rm new-player
[[ $(bash "$script" "$tmp") == "$stamp" ]]
