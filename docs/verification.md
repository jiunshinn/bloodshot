# Bloodshot 0.3.0 verification

The test host ran Ubuntu 26.04 x86-64 and Blood 0.0.28.
Desktop tests used private displays, temporary files and separate clipboards.

| Target | Result |
| --- | --- |
| Blood | Eight native tests passed. The compiler and linter found no errors, warnings or dead definitions. |
| Linux X11 | Xvfb tests covered selection, repeated launches, dragging, stacking, dismissal, clipboard, drawing, undo and PNG output. |
| Linux Wayland | Sway and the wlroots portal produced a 1600 × 1000 screenshot. All pixels matched the reference. XWayland put the preview 12 pixels from both bottom and right edges. |
| Portal error paths | An isolated D-Bus test rejected cancellation, remote file hosts, HTTP links and missing files. |
| Windows x64 | Wine 10 tests covered exact file and clipboard pixels, capture, pen, undo, drag, stacking and dismissal. Native Windows testing remains open. |
| macOS | Clang compiled the Blood output for Apple silicon and Intel. Linking, permissions and the ScreenCaptureKit callback still need testing on a Mac. |

## Linux timing

A test selected a 960 × 600 area on a 3840 × 2160 Xvfb desktop.
The timer started before the test sent the mouse release.
It stopped when the preview toolbar appeared in the bottom right corner.
The median was 7.03 ms over ten trials. Individual times ranged from 6.60 to 7.85 ms.
This measurement excludes startup and screen capture. It does not measure physical display latency.

## Local checks

Install the dependencies in the [README](../README.md).
Run these commands from the project directory.

```sh
blood check
blood lint --dead
blood test --engine native
blood build --release -o bloodshot
```

For a manual check, capture two areas with **+**. Move the stack to each corner.
Draw on one image and save it. Undo the stroke and copy the result.
Check that the other image keeps its original pixels.
