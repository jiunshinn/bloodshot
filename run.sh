#!/usr/bin/env bash
set -euo pipefail
# Keep the caller's working directory for relative input and output paths.
root=$(cd "$(dirname "$0")" && pwd)
if [[ ! -x "$root/build/bloodshot" ]]; then
    "$root/scripts/build.sh"
fi
exec "$root/build/bloodshot" "$@"
