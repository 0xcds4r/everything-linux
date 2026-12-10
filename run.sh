#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

if [ ! -x builds/everything ]; then
    ./build.sh
fi

exec ./builds/everything "$@"
