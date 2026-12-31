#!/usr/bin/env bash
# Create an ad hoc signed .app with the Qt runtime from the active Qt installation.
set -euo pipefail
cd "$(dirname "$0")/.."
command -v macdeployqt >/dev/null
command -v codesign >/dev/null
./scripts/build.sh "$@"
mkdir -p dist
stage=$(mktemp -d "$PWD/dist/stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
app="$stage/Bloodshot.app"
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Resources/licenses"
cp "${BLOODSHOT_BUILD_DIR:-build}"/{bloodshot,libbloodshot_ui.dylib} "$contents/MacOS/"
cp assets/logo.icns "$contents/Resources/Bloodshot.icns"
cp packaging/Info.plist "$contents/"
cp packaging/START.txt "$contents/Resources/"
cp assets/Inter-LICENSE.txt assets/icons/LICENSE "$contents/Resources/licenses/"
cp packaging/notices/* "$contents/Resources/licenses/"
macdeployqt "$app" -executable="$contents/MacOS/libbloodshot_ui.dylib" -no-strip -no-codesign -always-overwrite
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"
QT_QPA_PLATFORM=offscreen "$contents/MacOS/bloodshot" --sample --width 600 -o "$stage/test.png"
ditto -c -k --keepParent "$app" "dist/Bloodshot-macOS-$(uname -m).zip"
