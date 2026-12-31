#!/usr/bin/env bash
set -euo pipefail
# Private Weston compositor and message bus. Never connect to the user's portal.
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS WAYLAND_SOCKET
tmp=$(mktemp -d)
cleanup() {
    if [[ -n ${pid:-} ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" || true; fi
    rm -rf -- "$tmp"
}
trap cleanup EXIT
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" XDG_RUNTIME_DIR="$tmp"
export XDG_SESSION_TYPE=wayland QT_QPA_PLATFORM=wayland DBUS_SESSION_BUS_ADDRESS=unix:path=/dev/null
weston --backend=headless --renderer=pixman --shell=kiosk-shell.so --no-config \
    --socket=bloodshot-test --width=1500 --height=1024 --log="$tmp/weston.log" &
pid=$!
export WAYLAND_DISPLAY=bloodshot-test
for _ in {1..100}; do
    if [[ -S "$tmp/$WAYLAND_DISPLAY" ]]; then break; fi
    if ! kill -0 "$pid"; then cat "$tmp/weston.log" >&2; exit 1; fi
    sleep .05
done
[[ -S "$tmp/$WAYLAND_DISPLAY" ]]
cat > "$tmp/test.conf" <<CONF
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=$tmp</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
    <allow own="*"/>
  </policy>
</busconfig>
CONF
dbus-run-session --config-file="$tmp/test.conf" -- python3 tests/portal.py "${1:-build/bloodshot}"
