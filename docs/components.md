# Third-party components

Bloodshot links the Qt desktop runtime dynamically. Keep the libraries, plugins, and license files with the executable.

| Component | Use and source |
| --- | --- |
| [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) | Compiler and standard library. The source tree includes the [MIT notice](../packaging/notices/Blood.txt) and upstream notices. |
| [Qt Base](https://github.com/qt/qtbase), [Qt SVG](https://github.com/qt/qtsvg), [Qt Image Formats](https://github.com/qt/qtimageformats), [Qt Wayland](https://github.com/qt/qtwayland) | Desktop runtime and codecs. The Ubuntu 26.04 build uses Qt 6.10.2. The other packages use Qt 6.8.3. |
| [LayerShellQt](https://invent.kde.org/plasma/layer-shell-qt) | Optional native Wayland corner placement. The Ubuntu build uses 6.6.4. The portable build uses [6.4.5](https://download.kde.org/stable/plasma/6.4.5/layer-shell-qt-6.4.5.tar.xz). |
| [ICU 73.2](https://github.com/unicode-org/icu/tree/release-73-2) | Unicode support in the portable Linux build. See the [ICU notices](https://github.com/unicode-org/icu/blob/release-73-2/icu4c/LICENSE). |
| [libdeflate 1.23](https://github.com/ebiggers/libdeflate/releases/tag/v1.23) | Optional fast PNG encoder. See the [notice](../packaging/notices/libdeflate.txt). |
| [Tesseract](https://github.com/tesseract-ocr/tesseract), [language files](https://github.com/tesseract-ocr/tessdata_fast), [Leptonica](https://github.com/DanBloomberg/leptonica) | Optional local OCR. The Ubuntu 26.04 build includes Tesseract 5.5 and English data. |
| [Inter 4.1](https://github.com/rsms/inter/releases/tag/v4.1) | Interface font. See the [SIL Open Font License](../assets/Inter-LICENSE.txt). |
| [Lucide](https://lucide.dev/) | Selected SVG icons from lucide-static 0.544.0. See the [ISC and MIT notices](../assets/icons/LICENSE). |

Qt publishes [6.8.3 source archives](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/).
Ubuntu publishes the corresponding Linux packages in its [source archive](https://archive.ubuntu.com/ubuntu/pool/).
The app icon and coastal sample are local SVG files in `assets`.
