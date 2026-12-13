#!/usr/bin/env bash
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"
# Analyse project sources with GoogleTest's model and omit library-generated JSON converters.
options=(--std=c++23 --library=googletest --enable=warning,performance,portability
         -Iinclude --max-configs=12 '-DNLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(...)='
         '--template={file}:{line}: {severity}: {message} [{id}]')

# The deadline benchmark has a driver and a separately compiled engine variant.
git ls-files -- app benchmarks include src tests |
    grep -E '\.(cpp|hpp)$' |
    cppcheck "${options[@]}" -UVARIANT --file-list=- -j4
cppcheck "${options[@]}" -DVARIANT=candidate benchmarks/deadline-polling/deadline_polling.cpp
