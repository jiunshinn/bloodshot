#!/usr/bin/env bash
# Integration test for the real xdg-desktop-portal and wlroots backend.
# Use a new home, compositor, D-Bus session and permission store.
set -euo pipefail
app=$(realpath "${1:-build/bloodshot}")
prefix=${BLOODSHOT_WLR_PREFIX:-/usr}
xml=${WLR_VIRTUAL_POINTER_XML:-/usr/share/wlr-protocols/unstable/wlr-virtual-pointer-unstable-v1.xml}
dir=$(mktemp -d "/tmp/bloodshot-wlr.XXXXXXXX")
trap 'rm -rf -- "$dir"' EXIT
mkdir -p "$dir"/{run,home,config,cache,data/applications,tmp,portals}
chmod 700 "$dir/run"
if [[ -f "$(dirname "$app")/register-linux.py" ]]; then
    XDG_DATA_HOME="$dir/data" python3 "$(dirname "$app")/register-linux.py"
else
    cp packaging/app.bloodshot.Bloodshot.desktop "$dir/data/applications/"
fi
cp "$prefix/share/xdg-desktop-portal/portals/wlr.portal" /usr/share/xdg-desktop-portal/portals/gtk.portal "$dir/portals/"
if [[ -f "$xml" ]]; then
    "$prefix/bin/wayland-scanner" client-header "$xml" "$dir/pointer.h"
    "$prefix/bin/wayland-scanner" private-code "$xml" "$dir/pointer.c"
    cc -I"$dir" -I"$prefix/include" -O2 tests/wlr-drag.c "$dir/pointer.c" -l:libwayland-client.so.0 -o "$dir/gesture"
fi
cat > "$dir/bus.conf" <<CONF
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=$dir/run</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
    <allow own="*"/>
  </policy>
</busconfig>
CONF
cat > "$dir/sway.conf" <<'CONF'
xwayland disable
output * mode 1600x1000
output * bg #224460 solid_color
default_border none
seat seat0 fallback true
CONF
cat > "$dir/portals/portals.conf" <<'CONF'
[preferred]
default=none
org.freedesktop.impl.portal.Access=gtk
org.freedesktop.impl.portal.Screenshot=wlr
CONF
env -i PATH="$(dirname "$app"):$prefix/bin:/usr/bin:/bin" HOME="$dir/home" USER="$(id -un)" LANG=C.UTF-8 \
    LD_LIBRARY_PATH="$prefix/lib/$(cc -print-multiarch)" XDG_RUNTIME_DIR="$dir/run" TMPDIR="$dir/tmp" \
    XDG_CONFIG_HOME="$dir/config" XDG_DATA_HOME="$dir/data" XDG_CACHE_HOME="$dir/cache" XDG_STATE_HOME="$dir/state" \
    XDG_CURRENT_DESKTOP=sway XDG_SESSION_TYPE=wayland XDG_DESKTOP_PORTAL_DIR="$dir/portals" \
    DBUS_SYSTEM_BUS_ADDRESS=unix:path=/dev/null WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 \
    WLR_HEADLESS_OUTPUTS=1 LIBGL_ALWAYS_SOFTWARE=1 GSETTINGS_BACKEND=memory NO_AT_BRIDGE=1 \
    dbus-run-session --config-file="$dir/bus.conf" -- bash -euo pipefail -s -- "$dir" "$prefix" "$app" <<'SESSION'
dir=$1
prefix=$2
app=$3
cd "$dir"
[[ "$HOME" == "$dir/home" && "$XDG_RUNTIME_DIR" == "$dir/run" && "$DBUS_SESSION_BUS_ADDRESS" == *"$dir/run"* ]]
pids=()
start_service() {
    local name=$1
    shift
    "$@" > "$name.log" 2>&1 &
    pids=("$!" "${pids[@]}")
}
finish() {
    local code=$?
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
    for pid in "${pids[@]}"; do wait "$pid" || true; done
    if (( code )); then tail -n 10 ./*.log >&2; fi
}
trap finish EXIT
start_service sway sway -c "$dir/sway.conf"
export WAYLAND_DISPLAY=wayland-1
for i in {1..100}; do
    if [[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]]; then break; fi
    sleep .05
done
[[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]]
sockets=("$XDG_RUNTIME_DIR"/sway-ipc*.sock)
export SWAYSOCK="${sockets[0]}"
[[ -S "$SWAYSOCK" ]]
start_service permission /usr/libexec/xdg-permission-store
start_service pipewire pipewire
gdbus wait --session -t 5 org.freedesktop.impl.portal.PermissionStore
start_service backend "$prefix/libexec/xdg-desktop-portal-wlr" -l DEBUG
start_service access /usr/libexec/xdg-desktop-portal-gtk
gdbus wait --session -t 5 org.freedesktop.impl.portal.desktop.wlr
gdbus wait --session -t 5 org.freedesktop.impl.portal.desktop.gtk
start_service portal /usr/libexec/xdg-desktop-portal -v
gdbus wait --session -t 5 org.freedesktop.portal.Desktop
start_service scene env -u LD_LIBRARY_PATH "$app" --sample --edit
for i in {1..100}; do
    if swaymsg -t get_tree | grep -F 'Sunset Coast' >/dev/null; then break; fi
    sleep .05
done
swaymsg -t get_tree | grep -F 'Sunset Coast' >/dev/null
sleep .25
grim "$dir/reference.png"
timeout 12 env -u LD_LIBRARY_PATH "$app" --screen -o "$dir/bloodshot.png"
python3 - <<'PY'
from PIL import Image, ImageChops
a,b = (Image.open(name+'.png').convert('RGB') for name in ('reference','bloodshot'))
assert a.size == b.size == (1600,1000)
assert a.getextrema()[0][1]-a.getextrema()[0][0] > 100
assert ImageChops.difference(a,b).getbbox() is None
print('PASS   Screen capture through the wlroots portal matches all reference pixels')
PY
# A pure Wayland session has no X server. Check layer placement and capture exclusion.
if ldd "$(dirname "$app")/libbloodshot_ui.so" | grep 'libLayerShellQtInterface' >/dev/null; then
    start_service stack env -u LD_LIBRARY_PATH BLOODSHOT_TIMINGS=1 "$app" --screen --corner top-left
    for i in {1..100}; do
        if grep -q 'bloodshot.preview_ready' stack.log; then break; fi
        sleep .05
    done
    grep -q 'bloodshot.preview_ready' stack.log
    sleep .18
    grim "$dir/with-stack.png"
    timeout 12 env -u LD_LIBRARY_PATH "$app" --screen -o "$dir/clean.png"
    sleep .2
    grim "$dir/returned.png"
    python3 - <<'PY'
from PIL import Image, ImageChops
def image(name):
    return Image.open(name+'.png').convert('RGB')
original = image('reference')
current = image('with-stack')
box = ImageChops.difference(original,current).getbbox()
assert box == (18,18,244,161), box
assert ImageChops.difference(original,image('clean')).getbbox() is None
assert ImageChops.difference(current,image('returned')).getbbox() is None
print('PASS   Native Wayland preview in top left, clean batch capture and restore')
PY
    if [[ -x ./gesture ]]; then
        ./gesture "$XDG_RUNTIME_DIR" 108 74 1477 921
        sleep .2
        grim "$dir/bottom.png"
        ./gesture "$XDG_RUNTIME_DIR" 1460 880 1498 75
        sleep .2
        grim "$dir/right.png"
        python3 - <<'PY'
from PIL import Image, ImageChops
reference=Image.open('reference.png').convert('RGB')
for image, bounds in [('bottom.png',(1356,839,1582,982)), ('right.png',(1356,18,1582,161))]:
    box=ImageChops.difference(reference,Image.open(image).convert('RGB')).getbbox()
    assert box==bounds, (image,box)
print('PASS   Drag a native Wayland preview between three corners')
PY
    fi
fi
if [[ ! -x ./gesture ]]; then
    echo 'SKIP   Set WLR_VIRTUAL_POINTER_XML to test area capture.'
    exit 0
fi
start_service selection timeout 12 env -u LD_LIBRARY_PATH "$app" --area -o "$dir/region.png"
client=${pids[0]}
for i in {1..80}; do
    if grep -q 'option interactive: 1' backend.log; then break; fi
    sleep .05
done
sleep .25
./gesture "$XDG_RUNTIME_DIR"
wait "$client"
python3 - <<'PY'
from PIL import Image, ImageChops
a,b = (Image.open(name+'.png').convert('RGB') for name in ('reference','region'))
# slurp includes the two endpoints in the captured region.
assert b.size == (521,371), b.size
assert ImageChops.difference(a.crop((100,200,621,571)),b).getbbox() is None
print('PASS   Area capture through the wlroots portal matches the selected pixels')
PY
SESSION
