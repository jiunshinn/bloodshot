#!/usr/bin/env bash
set -euo pipefail
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" XDG_RUNTIME_DIR="$tmp"
export XDG_SESSION_TYPE=x11 QT_QPA_PLATFORM=xcb DBUS_SESSION_BUS_ADDRESS=unix:path=/dev/null
export QT_LOGGING_RULES='qt.qpa.theme.*=false'
xvfb-run --auto-servernum --server-args='-screen 0 3840x2160x24 -nolisten tcp -noreset' \
    bash -c 'export BLOODSHOT_TEST_DISPLAY="$DISPLAY"; exec python3 tests/benchmark.py "$1"' bash "${1:-build/bloodshot}"
