#!/usr/bin/env bash
# Print a sortable build ID only when the checkout is clean. Ignored files
# such as local credentials, build products and game logs are fine.
set -eu
cd "$1"
revision=""
if changes=$(git status --porcelain=v1 --untracked-files=normal) && [[ -z $changes ]]; then
    revision=$(TZ=UTC git show -s --date=format-local:%Y%m%dT%H%M%SZ --format=%cd_%H HEAD)
fi

if [[ $# == 2 ]]; then
    # At startup the checkout must still match the clean build.
    [[ -n $revision && $revision == "$2" ]]
else
    printf '%s\n' "$revision"
fi
