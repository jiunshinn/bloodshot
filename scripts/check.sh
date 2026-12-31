#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
blood check
blood lint --dead
blood test --engine native
blood test --engine native --seeds 256
./scripts/build.sh
build_dir=${BLOODSHOT_BUILD_DIR:-build}
if [[ -x .tools/host/usr/bin/cmake ]]; then
    prefix="$PWD/.tools/host/usr"
    lib="$prefix/lib/$(c++ -print-multiarch)"
    export PATH="$prefix/bin:$PATH"
    export LD_LIBRARY_PATH="$lib/weston:$lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export WESTON_DATA_DIR="$prefix/share/weston"
    export WESTON_MODULE_MAP="headless-backend.so=$lib/libweston-14/headless-backend.so;kiosk-shell.so=$lib/weston/kiosk-shell.so"
    export TESSDATA_PREFIX="$prefix/share/tesseract-ocr/5/tessdata"
fi
ctest --test-dir "$build_dir" --build-config Release --output-on-failure
if [[ ${1:-} == --desktop ]]; then
    python3 tests/cli.py "$build_dir/bloodshot"
    tests/desktop.sh "$build_dir/bloodshot"
    tests/scaling.sh "$build_dir/bloodshot"
    tests/wayland.sh "$build_dir/bloodshot"
fi
