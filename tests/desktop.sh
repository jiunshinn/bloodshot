#!/usr/bin/env bash
set -euo pipefail
# Never exercise screen capture, text input or the clipboard on a user's display.
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET
export XDG_SESSION_TYPE=x11 QT_QPA_PLATFORM=xcb DBUS_SESSION_BUS_ADDRESS=unix:path=/dev/null
export QT_LOGGING_RULES='qt.qpa.theme.*=false'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" XDG_RUNTIME_DIR="$tmp"
xvfb-run --auto-servernum --server-args='-screen 0 1500x1024x24 -nolisten tcp' \
    bash -c 'export BLOODSHOT_TEST_DISPLAY="$DISPLAY"; python3 -B tests/previews.py "$@" && exec python3 -B tests/desktop.py "$@"' bash "${@:-build/bloodshot}"
