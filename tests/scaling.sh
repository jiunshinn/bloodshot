#!/usr/bin/env bash
set -euo pipefail
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export XDG_SESSION_TYPE=x11 QT_QPA_PLATFORM=xcb DBUS_SESSION_BUS_ADDRESS=unix:path=/dev/null
export QT_LOGGING_RULES='qt.qpa.theme.*=false'
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" XDG_RUNTIME_DIR="$tmp"
for resolution in 3000x2040 1366x768 1024x768; do
    xvfb-run --auto-servernum --server-args="-screen 0 ${resolution}x24 -nolisten tcp -noreset" \
    bash -c 'export BLOODSHOT_TEST_DISPLAY="$DISPLAY"; exec python3 -B tests/scaling.py "$1"' bash "${1:-build/bloodshot}"
done
