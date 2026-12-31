#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build_dir=${BLOODSHOT_BUILD_DIR:-build}
# A local toolchain can coexist with a system-wide Qt installation.
prefix="$PWD/.tools/host/usr"
local_qt=false
if [[ $(uname -s) == Linux && -x "$prefix/bin/cmake" ]]; then
    arch=$(c++ -print-multiarch)
    libs="$prefix/lib/$arch"
    export PATH="$prefix/bin:$PATH"
    export LD_LIBRARY_PATH="$libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export CMAKE_PREFIX_PATH="$prefix${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
    export QT_PLUGIN_PATH="$libs/qt6/plugins"
    export PKG_CONFIG_PATH="$libs/pkgconfig"
    export PKG_CONFIG_SYSROOT_DIR="$PWD/.tools/host"
    export BLOODSHOT_DOCS="$prefix/share/doc"
    if [[ -z ${BLOODSHOT_QT_PREFIX:-} && -z ${BLOODSHOT_BUNDLE_TESSDATA+x} && -f "$prefix/share/tesseract-ocr/5/tessdata/eng.traineddata" ]]; then
        export BLOODSHOT_BUNDLE_TESSDATA="$prefix/share/tesseract-ocr/5/tessdata"
    fi
    local_qt=true
fi
if [[ -n ${BLOODSHOT_QT_PREFIX:-} ]]; then
    export CMAKE_PREFIX_PATH="$BLOODSHOT_QT_PREFIX${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
    export QT_PLUGIN_PATH="$BLOODSHOT_QT_PREFIX/plugins"
    if [[ $(uname -s) == Linux ]]; then
        export LD_LIBRARY_PATH="$BLOODSHOT_QT_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        local_qt=true
    fi
fi
export BLOOD_CPU="${BLOOD_CPU:-generic}"
cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release "-DBLOODSHOT_CPU=$BLOOD_CPU" "$@"
cmake --build "$build_dir" --config Release --parallel
if $local_qt; then ./scripts/runtime-linux.sh "$build_dir"; fi
