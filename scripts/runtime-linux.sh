#!/usr/bin/env bash
# Stage the Qt runtime and its extra desktop libraries for the current Linux distribution.
# Run after the release build. System glibc, graphics drivers, X11 and Wayland stay system-owned.
set -euo pipefail
cd "$(dirname "$0")/.."
dest=${1:-build}
plugins=${QT_PLUGIN_PATH:-$(qtpaths6 --query QT_INSTALL_PLUGINS)}
plugins=${plugins%%:*}
[[ -f "$dest/libbloodshot_ui.so" && -f "$dest/bloodshot" ]] || { echo 'Build Bloodshot first.' >&2; exit 1; }
[[ ! -L "$dest/lib" ]] || { echo 'Choose a real staging directory.' >&2; exit 1; }
command -v patchelf >/dev/null
mkdir -p "$dest/lib" "$dest/licenses"
cp assets/Inter-LICENSE.txt "$dest/licenses/"
cp packaging/notices/* "$dest/licenses/"
cp assets/icons/LICENSE "$dest/licenses/Lucide.txt"
if [[ -n ${BLOODSHOT_QT_PREFIX:-} ]]; then
    for notice in "$BLOODSHOT_QT_PREFIX"/sbom/*-[0-9]*.[0-9]*.[0-9].spdx; do
        if [[ -f "$notice" ]]; then cp "$notice" "$dest/licenses/"; fi
    done
fi
for plugin in "$plugins"/platforms/libq{xcb,offscreen,wayland*}.so \
    "$plugins"/imageformats/libq{jpeg,webp}.so \
    "$plugins"/platforminputcontexts/*.so "$plugins"/wayland-decoration-client/*.so \
    "$plugins"/wayland-graphics-integration-client/libqt-plugin-wayland-egl.so \
    "$plugins"/wayland-shell-integration/libxdg-shell.so; do
    [[ -f "$plugin" ]] || continue
    sub=$(basename "$(dirname "$plugin")")
    target="$dest/plugins/$sub/$(basename "$plugin")"
    mkdir -p "$dest/plugins/$sub"
    cp -L "$plugin" "$target"
    patchelf --force-rpath --set-rpath '$ORIGIN/../../lib' "$target"
done
for platform in xcb offscreen; do
    [[ -f "$dest/plugins/platforms/libq$platform.so" ]] || { echo "Missing Qt $platform plugin." >&2; exit 1; }
done
printf '[Paths]\nPlugins=plugins\n' > "$dest/qt.conf"

# An optional Tesseract installed in the staging environment can travel with the app.
programs=("$dest/libbloodshot_ui.so" "$dest"/plugins/*/*.so)
if [[ -n ${BLOODSHOT_BUNDLE_TESSDATA:-} ]]; then
    mkdir -p "$dest/ocr/tessdata"
    cp "$(command -v tesseract)" "$dest/ocr/tesseract"
    cp "$BLOODSHOT_BUNDLE_TESSDATA"/*.traineddata "$dest/ocr/tessdata/"
    cp /usr/share/common-licenses/Apache-2.0 "$dest/licenses/"
    patchelf --force-rpath --set-rpath '$ORIGIN/../lib' "$dest/ocr/tesseract"
    programs+=("$dest/ocr/tesseract")
fi
# Collect all Qt dependencies before copying. Never edit installed libraries.
deps=$(for file in "${programs[@]}"; do ldd "$file"; done | awk '/ => \// {print $1, $3}' | sort -u -k1,1)
while read -r name file; do
    # The XCB helpers must work on the oldest supported glibc.
    if [[ -n ${BLOODSHOT_XCB_ROOT:-} && ( "$name" == libxcb-* || "$name" == libxkbcommon-x11.* ) ]]; then
        file="$BLOODSHOT_XCB_ROOT/usr/lib/$(c++ -print-multiarch)/$name"
    fi
    if [[ "$name" == libicu*.so.* ]]; then
        [[ -n ${BLOODSHOT_ICU_LICENSE:-} ]] || continue
        cp "$BLOODSHOT_ICU_LICENSE" "$dest/licenses/ICU.txt"
    fi
    case "$name" in
        libQt6*|libLayerShellQtInterface.*|libicu*.so.*|libb2.*|libdouble-conversion.*|libmd4c.*|libpcre2-16.*|libOpenGL.*|libxcb-cursor.*|libxcb-icccm.*|libxcb-image.*|libxcb-keysyms.*|libxcb-render-util.*|libxcb-util.*|libxcb-xinput.*|libxcb-xkb.*|libxkbcommon-x11.*|libtesseract.*|libleptonica.*|libdeflate.*)
            if [[ ! -e "$dest/lib/$name" || ! "$file" -ef "$dest/lib/$name" ]]; then
                cp -L "$file" "$dest/lib/$name"
                patchelf --force-rpath --set-rpath '$ORIGIN' "$dest/lib/$name"
            fi
            ;;
    esac
done <<< "$deps"
if [[ -n ${BLOODSHOT_LAYER_SOURCE:-} && -f "$dest/lib/libLayerShellQtInterface.so.6" ]]; then
    cp "$BLOODSHOT_LAYER_SOURCE" "$dest/licenses/"
fi
for pkg in liblayershellqtinterface6 libqt6core6t64 libqt6core6 libqt6svg6 qt6-image-formats-plugins qt6-wayland libqt6waylandclient6 libb2-1 libdouble-conversion3 libmd4c0 libpcre2-16-0 libopengl0 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 libxcb-util1 libxcb-xinput0 libxcb-xkb1 libxkbcommon-x11-0 libtesseract5 libleptonica6 tesseract-ocr tesseract-ocr-eng tesseract-ocr-osd libdeflate0; do
    if [[ -n ${BLOODSHOT_QT_PREFIX:-} && "$pkg" == *qt6* ]]; then continue; fi
    if [[ "$pkg" == liblayershellqtinterface6 && ( -n ${BLOODSHOT_LAYER_SOURCE:-} || ! -e "$dest/lib/libLayerShellQtInterface.so.6" ) ]]; then continue; fi
    if [[ ! -d "$dest/ocr" && ( "$pkg" == *tesseract* || "$pkg" == libleptonica* ) ]]; then continue; fi
    docs=${BLOODSHOT_DOCS:-/usr/share/doc}
    if [[ -n ${BLOODSHOT_XCB_ROOT:-} && ( "$pkg" == libxcb-* || "$pkg" == libxkbcommon-x11-* ) ]]; then
        docs="$BLOODSHOT_XCB_ROOT/usr/share/doc"
    fi
    for doc in "$docs" /usr/share/doc; do
        if [[ -r "$doc/$pkg/copyright" ]]; then cp "$doc/$pkg/copyright" "$dest/licenses/$pkg.txt"; break; fi
    done
done
for file in "${programs[@]}"; do
    if env -u LD_LIBRARY_PATH ldd "$file" | grep 'not found'; then
        echo "Missing dependency of $file" >&2
        exit 1
    fi
done
echo "Staged Linux runtime in $dest"
