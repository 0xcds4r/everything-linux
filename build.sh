#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

jobs="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"

make -j"$jobs" "$@"

if [ "$#" -eq 0 ]; then
    printf 'Built: %s\n' "$(pwd)/builds/everything"
fi
