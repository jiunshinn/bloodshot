#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/build.sh "$@"
mkdir -p dist
stage=$(mktemp -d "$PWD/dist/stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
name=Bloodshot-Linux-$(uname -m)
if [[ -n ${BLOODSHOT_ICU_LICENSE:-} ]]; then name=Bloodshot-Linux-portable-$(uname -m); fi
build_dir=${BLOODSHOT_BUILD_DIR:-build}
bundle="$stage/$name"
mkdir -p "$bundle"
cp "$build_dir/bloodshot" "$build_dir/libbloodshot_ui.so" "$bundle/"
if [[ -d "$build_dir/plugins" && -d "$build_dir/lib" && -f "$build_dir/qt.conf" ]]; then
    cp -a "$build_dir"/{plugins,lib,licenses,qt.conf} "$bundle/"
    if [[ -d "$build_dir/ocr" ]]; then cp -a "$build_dir/ocr" "$bundle/"; fi
else
    ./scripts/runtime-linux.sh "$bundle"
fi
cp README.md packaging/START.txt scripts/register-linux.py "$bundle/"
cp -R docs "$bundle/"
mkdir -p "$bundle/assets/icons" "$bundle/packaging/notices"
cp assets/{Inter-LICENSE.txt,logo.svg} "$bundle/assets/"
cp packaging/app.bloodshot.Bloodshot.desktop "$bundle/packaging/"
cp assets/icons/LICENSE "$bundle/assets/icons/"
cp packaging/notices/{Blood,libdeflate}.txt "$bundle/packaging/notices/"
env -u LD_LIBRARY_PATH -u QT_PLUGIN_PATH QT_QPA_PLATFORM=offscreen \
    "$bundle/bloodshot" --sample --width 600 -o "$stage/check.png"
tar -czf "dist/$name.tar.gz" -C "$stage" "$name"
echo "Wrote dist/$name.tar.gz"
