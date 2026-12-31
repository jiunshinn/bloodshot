# Build and package Bloodshot

## Use a release archive

Extract the complete archive into a new folder. Keep the program, libraries, and plugins together.
You only need the Blood compiler for a source build.

| Archive | Start the app | Scope |
| --- | --- | --- |
| Linux portable x86_64 | Run `./bloodshot` in the extracted folder. | Includes Qt 6.8.3 and ICU 73. Tested with Ubuntu 22.04 and 26.04 libraries. Install Tesseract separately for OCR. |
| Linux x86_64 | Run `./bloodshot` in the extracted folder. | Ubuntu 26.04 desktop. Includes Qt 6.10.2, Tesseract, and English data. |
| Windows x64 | Open `bloodshot.exe`. | Unsigned preview. The [test report](verification.md) covers Wine. |
| macOS arm64 | Open `Bloodshot.app`. | Apple silicon with macOS 15 or later. This preview has an ad hoc signature. It has no Apple notarization. |

Use a local build if system policy blocks a preview. Keep the system protection settings active.
Both Linux packages use the system graphics, font, and glibc libraries. Try the portable archive first on other distributions.
Use the source build if your distribution lacks a runtime dependency.

Drag to capture an area. Press `Esc` to cancel.
For a test without desktop access, run `bloodshot --sample` and click the preview to draw.
On macOS, grant screen recording access to the app or terminal when macOS asks.
On Wayland, use the screen chooser from your desktop. A portal can restrict the available capture modes.

To enable text recognition, put Tesseract and language data on the computer.
Bloodshot looks for `tesseract` on `PATH` first. The Ubuntu 26.04 archive also includes a local copy.
Set `BLOODSHOT_OCR_LANG=eng+kor` to use English and Korean data together. Install both languages first.

### Optional Linux application menu entry

Keep the extracted folder in a fixed location. From that folder, run `./register-linux.py` with Python 3.
The script adds a desktop entry under your own data directory. The entry points to the executable in that folder.
It includes three capture actions. The desktop controls which actions it shows.
Run `./register-linux.py --remove` before you move or delete the folder.
For a local source build, use `./scripts/register-linux.py` and `./scripts/register-linux.py --remove`.

## Build from source

Start in the source directory. Use [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28).
Follow the [upstream installation guide](https://github.com/anomalyco/blood/tree/v0.0.28#get-started) for your platform.
Blood is in pre-alpha. The project pins its compiler in `package.blood`.
The installed skill lives at `~/.blood/default/share/skill/SKILL.md` on Linux and macOS.

Use CMake 3.21 or later, a C++17 compiler, and Qt 6.4 or later.
Install the Qt Widgets, Network, Concurrent, SVG, and image format modules. The WebP codec needs Qt Image Formats.
Set `CMAKE_PREFIX_PATH` to your Qt installation if CMake cannot locate Qt.
Add the matching Qt tools to `PATH`.

### Linux

Use Clang 16 or later for Blood. Install the compiler and desktop dependencies.
On Ubuntu, use these package names.

```sh
sudo apt install build-essential clang cmake ninja-build pkg-config \
    qt6-base-dev qt6-svg-dev qt6-wayland qt6-image-formats-plugins \
    libx11-dev libxcb-shm0-dev libdeflate-dev patchelf
```

Install a screenshot portal for your desktop if you use Wayland.
For native corner placement on supporting Wayland desktops, install LayerShellQt 6.4 or later.
Ubuntu provides `liblayershellqtinterface-dev` for supported releases.
Bloodshot can use XWayland for positioning. Capture still uses the portal.
A compositor without layer surfaces or XWayland can choose the preview position itself.
Install `tesseract-ocr` and `tesseract-ocr-eng` for local text recognition.

```sh
blood --version
./scripts/build.sh -G Ninja
./run.sh
./scripts/package-linux.sh
```

Choose the generator on the first build only. Run `./scripts/build.sh` after source changes.
The build uses a private Qt installation if this workspace contains `.tools/host/usr/bin/cmake`.
A clean checkout uses system packages. The Bash launcher preserves the current folder for relative paths.

The package script stages Qt and selected libraries in the archive.
Set `BLOODSHOT_BUNDLE_TESSDATA` to a directory of trained data to include local OCR in a package.
For a system Qt installation, you can install the program and desktop entry with CMake.

```sh
cmake --install build --prefix "$HOME/.local"
```

Add `$HOME/.local/bin` to `PATH` for desktop actions.
Use the archive when Qt lives only in the private build directory.

#### Portable Linux package

Use a separate build directory for each Qt version. The portable build uses the Qt 6.8.3 Linux GCC kit.
Include Qt SVG, Wayland, Image Formats, and the matching ICU libraries.
Use XCB runtime packages from the oldest distribution you support. Keep their original paths under a separate root.
Set the paths below to the local copies. Use the license from the ICU version in the Qt kit.

```sh
export BLOODSHOT_BUILD_DIR=build-portable
export BLOODSHOT_QT_PREFIX=/path/to/6.8.3/gcc_64
export BLOODSHOT_ICU_LICENSE=/path/to/ICU-73.txt
export BLOODSHOT_XCB_ROOT=/path/to/ubuntu-22.04-root
export BLOOD_CC="$PWD/scripts/clang-glibc235.sh"
./scripts/package-linux.sh -G Ninja
```

The compiler driver requests relocations that glibc 2.35 can load. The XCB root supplies the helper libraries and notices.
Test the extracted package on the intended desktop. A newer host toolchain can introduce newer system requirements.

### macOS

Use an Apple silicon Mac with macOS 15 or later. Install Xcode Command Line Tools.
Use a matching Qt installation with `macdeployqt` on `PATH`.

```sh
./scripts/build.sh -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
./run.sh
./scripts/package-macos.sh
```

The package script copies Qt, applies an ad hoc signature, and runs a local export check.
Use an Apple developer identity and notarization for public distribution.

### Windows

Follow the [Blood Windows guide](https://github.com/anomalyco/blood/blob/v0.0.28/docs/windows-bootstrap.md).
Use Windows 10 or 11 x64. Install Visual Studio C++ Build Tools, the Windows SDK, LLVM with Clang and LLD, and PowerShell 7.
Use the MSVC x64 Qt build. Include `windeployqt` in `PATH`.
Open an x64 Visual Studio developer shell. Adjust the Qt folder for your installation.

```powershell
$env:CMAKE_PREFIX_PATH = 'C:\Qt\6.8.3\msvc2022_64'
$env:PATH = "$env:CMAKE_PREFIX_PATH\bin;$env:PATH"
blood --version
.\scripts\package-windows.ps1
ctest --test-dir build -C Release --output-on-failure
```

The package script stages Qt beside the Blood executable. It checks a PNG export before creating the archive.
The Windows compiler support in Blood 0.0.28 is experimental.

## Build options

CMake builds the Blood executable and the desktop library. Keep the library next to the executable.
The `blood build` command alone cannot build the Qt library.

- Use `-DBLOODSHOT_FAST_PNG=OFF` to test the Qt encoder without libdeflate.
- Use `-DBLOODSHOT_LAYER_SHELL=OFF` to build without the optional Wayland layer interface.
- Use `-DBLOODSHOT_SHM=OFF` to test Qt capture on X11 without shared memory.
- Set `BLOOD_CPU` before running `scripts/build.sh` to override the default `generic` target.
- Run `cmake --build build --target icons` to regenerate the Windows and macOS icons from `assets/logo.svg`.

See the [test commands and measurements](verification.md) and [component notices](components.md).
