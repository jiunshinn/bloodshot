# Verification for Bloodshot 0.2.0

Tests used private desktops, local fixtures, and isolated clipboards.
The host ran Ubuntu 26.04 x86_64 on an AMD Ryzen 7 PRO 5850U.
The source build used Blood 0.0.28 and Clang 21.

## Desktop coverage

| Target | Checks | Limits |
| --- | --- | --- |
| Linux X11 | Area, window, screen, four corners, drawing, clipboard, file output, tray and local OCR | Xvfb used virtual displays. |
| Linux Wayland | Full screen and area through the wlroots portal. Preview placement, drag, hide and restore on Sway. | One virtual output. Other compositors control their own chooser and positioning. |
| Portable Linux | File and desktop tests with Ubuntu 22.04 libraries. Native layer placement on Sway with Qt 6.8.3. | The Ubuntu 22.04 test used glibc 2.35 and the host kernel. |
| Windows x64 | Capture, stack, drawing, undo, clipboard, file conversions and dismissal in Wine 10 | No native Windows test. This build has no publisher signature. |
| macOS arm64 | Bundle metadata, dependency paths, code pages and resource hashes after extraction | No macOS runtime test. The app has an ad hoc signature. Apple has not notarized it. |

Both cross-builds use Blood release IR. Windows uses MinGW and a UTF-8 argument adapter.
The macOS build uses Clang, Zig and LLD. The checks covered 13 binaries with 24 architecture slices.
The checks cannot establish Gatekeeper acceptance.

## Behavior

- Launch starts area selection. A reverse drag and a normal drag give the expected source pixels.
- On X11, the original window keeps keyboard focus during selection, preview and direct copy.
- Each preview has its own image and undo history. Saving an older preview leaves the other images unchanged.
- A new screenshot excludes the stack. A separate file capture restores an open drawing with its marks intact.
- The stack remembers its corner. A ninth capture cannot remove an earlier unsaved screenshot.
- Two inputs that differ only under a privacy cover produce identical previews and output pixels.
- The tests cover the pen, shapes, text, color picker, zoom, crop, resize, page joins and separate pins.
- The file tests cover Unicode paths, alpha, source metadata removal, PNG, JPEG, WebP, and failed saves.
- Display scaling tests cover 125%, 150%, and 200%. The smallest test display is 1024 × 768 at 200%.
- A test portal on Weston covers immediate replies, cancellation, denial, older interfaces and remote file rejection.
- Real portal tests compare the full 1600 × 1000 image and a 521 × 371 selection with reference pixels.

Blood passed 20 native tests, lint, and 256 generated zoom cases.
CTest ran the Blood suite, version check, file export and desktop interface tests.
The desktop tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. The sanitizer run disabled leak detection.

## Local speed measurements

These are application timings from a release build on a 3840 × 2160 virtual X11 desktop.
The build used Qt 6.10.2, shared memory, and libdeflate. The drawing window measured 1200 × 860.
The detailed scene used a separate window with the sample image.

| Operation | Samples | Median | 95th percentile |
| --- | ---: | ---: | ---: |
| Launch to area selector | 16 | 95.71 ms | 97.68 ms |
| Repeated shortcut to area selector | 16 | 63.15 ms | 69.19 ms |
| Release a 960 × 600 area to preview | 16 | 18.85 ms | 19.78 ms |
| Selection redraw during a drag | 117 | 0.91 ms | 1.19 ms |
| Launch to full-screen preview, detailed scene | 16 | 73.05 ms | 74.54 ms |
| Repeated full-screen capture in a running app | 16 | 11.23 ms | 16.93 ms |
| Same capture including shortcut process startup | 16 | 34.94 ms | 41.32 ms |
| Pen redraw on a detailed 4K capture | 128 | 1.15 ms | 1.39 ms |
| Launch through PNG save, detailed scene | 10 | 138.78 ms | 142.00 ms |

The repeated tests dismiss the new preview between captures. This lets the app reuse a buffer when no image still references it.
Keeping a full-screen screenshot open can require a new allocation on the next capture.
The idle preview used no measurable CPU ticks during a one-second sample.
Paint timings end at the application. Physical display refresh, compositor delays, disk speed and system permission prompts can change results.

## Run the checks

Run `./scripts/check.sh` for Blood, the release build and CTest.
The Linux desktop suite needs Python 3 with Pillow, D-Bus and PyGObject.
Install Xvfb, xauth, xdotool, xclip, dbus-run-session and Weston.
For the optional tray and OCR tests, install stalonetray and Tesseract with English data.

```sh
./scripts/check.sh --desktop
BLOODSHOT_TEST_OCR=1 BLOODSHOT_TEST_TRAY=1 ./scripts/check.sh --desktop
tests/benchmark.sh build/bloodshot
```

Use the shell launchers to create isolated displays. For the private development toolchain, run `source .tools/env` before the benchmark.

For a real portal test, install Sway, swaybg, grim, slurp, PipeWire, and the GTK and wlroots portal backends.
Run `tests/wlr.sh build/bloodshot`. The script creates a private home, Wayland display, session bus and permission store.
Install the Wayland development tools for the area and drag checks.
Set `WLR_VIRTUAL_POINTER_XML` to the local [virtual pointer protocol file](https://github.com/swaywm/wlr-protocols/blob/master/unstable/wlr-virtual-pointer-unstable-v1.xml).
The test sends gestures only inside the temporary compositor.
