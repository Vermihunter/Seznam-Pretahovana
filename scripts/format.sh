#!/usr/bin/env bash
set -euo pipefail

# Pin the formatter major so the check and apply commands agree across machines.
formatter=clang-format-14
case "${1:-check}" in
    check) options=(--dry-run --Werror) ;;
    apply) options=(-i) ;;
    *) echo "Usage: $0 [check|apply]" >&2; exit 2 ;;
esac

# Limit both modes to tracked, project-owned C++ files.
cd "$(git rev-parse --show-toplevel)"
git ls-files -z -- ':(top,glob)app/**/*.cpp' ':(top,glob)app/**/*.hpp' \
    ':(top,glob)benchmarks/**/*.cpp' ':(top,glob)benchmarks/**/*.hpp' \
    ':(top,glob)include/**/*.cpp' ':(top,glob)include/**/*.hpp' \
    ':(top,glob)src/**/*.cpp' ':(top,glob)src/**/*.hpp' \
    ':(top,glob)tests/**/*.cpp' ':(top,glob)tests/**/*.hpp' |
    xargs -0 -r "$formatter" -style=file "${options[@]}"
