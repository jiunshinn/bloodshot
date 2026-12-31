#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")" && pwd)
(
    cd "$root"
    mkdir -p build
    if [[ ! -x build/bloodshot ]] || [[ -n "$(find src package.blood package.lock -newer build/bloodshot -print -quit)" ]]; then
        if [[ -d .tools/lib ]]; then
            export LIBRARY_PATH="$PWD/.tools/lib${LIBRARY_PATH:+:$LIBRARY_PATH}"
        fi
        blood build --release -o build/bloodshot >&2
    fi
)
exec "$root/build/bloodshot" "$@"
