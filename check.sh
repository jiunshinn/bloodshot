#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

usage() {
    cat <<'EOF'
Usage: ./check.sh [--vm | --x11]
  default  Check, lint, build the release, run native tests and check the CLI.
  --vm     Check, lint and run pure tests in the Blood VM. No native build.
  --x11    Run the default checks and test capture on a private Linux display.

Run blood pkg fetch once before the first offline check.
EOF
}

if (( $# > 1 )); then usage >&2; exit 2; fi
case ${1:-} in
    ""|--vm|--x11) ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac

if ! command -v blood >/dev/null; then
    echo "Install Blood 0.0.28 and add it to PATH. See README.md." >&2
    exit 127
fi

# Keep the checks off the user's display and the Wayland screenshot portal.
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET XDG_SESSION_TYPE
blood --frozen check
blood --frozen lint --dead
if [[ ${1:-} == --vm ]]; then
    blood --frozen test --engine vm --skip-tag native
    exit 0
fi

# Match the optional local library directory in run.sh.
if [[ -d .tools/lib ]]; then
    export LIBRARY_PATH="$PWD/.tools/lib${LIBRARY_PATH:+:$LIBRARY_PATH}"
fi
mkdir -p build
blood --frozen build --release -o build/bloodshot
blood --frozen test --engine native

build/bloodshot --version
build/bloodshot --help
if [[ ${1:-} == --x11 ]]; then
    # Support an unpacked Ubuntu toolchain as well as system packages.
    if ! command -v xvfb-run >/dev/null && [[ -x .tools/host/usr/bin/xvfb-run ]]; then
        export PATH="$PATH:$PWD/.tools/host/usr/bin"
        export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    fi
    for tool in Xvfb xvfb-run xauth xdotool python3; do
        if ! command -v "$tool" >/dev/null; then
            echo "Missing $tool. See docs/verification.md for X11 test dependencies." >&2
            exit 127
        fi
    done
    xvfb-run -a -s '-screen 0 800x600x24 -retro -noreset' \
        env BLOODSHOT_TEST_X11=1 python3 -I tests/x11.py
fi
