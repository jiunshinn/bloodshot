# Verification

## Local checks

Install [Blood and the native tools](../README.md#build). Run `blood pkg fetch` once to cache the locked image package.
Run the following checks from the repository root. They use the cached packages.

| Linux or macOS command | Coverage |
| --- | --- |
| `./check.sh --vm` | Type checks, lint and pure tests. No desktop or native linker required. |
| `./check.sh` | Type checks, lint, release build, all native tests and CLI help and version. |
| `./check.sh --x11` | Linux only. Adds [private X11 tests](../tests/x11.py) for region capture, JSON, file protection and preview controls. |

On Ubuntu, install the optional X11 test tools with `sudo apt install xvfb xauth xdotool python3`.
The test uses a temporary home and a private Xvfb display. It compares the PNG from a mouse selection with the CLI output.
If `xvfb-run` is missing, the script checks `.tools/host/usr/bin` for local Ubuntu x64 tools.

Use these direct commands on Windows. Omit `.exe` on Linux and macOS.

```sh
blood --frozen check
blood --frozen lint --dead
blood --frozen test --engine native
blood --frozen build --release -o bloodshot.exe
```

List the tests with `blood --frozen test --list`.
Use `blood --frozen test --engine vm -k drawing` for the drawing test.
Run `blood --frozen test --engine native --tag native` for tests that need host effects.

### Troubleshooting

- If Blood reports a missing cached package, run `blood pkg fetch` with network access.
- If the linker cannot find X11 or portal libraries, install the Linux development packages.
  Both shell scripts also search `.tools/lib` when it exists.
- If the Linux cache is read-only, give Blood a writable cache outside the checkout.
  Keep the existing package cache when it already contains the locked dependency.

```sh
export BLOOD_PKG_CACHE="${BLOOD_PKG_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/blood/v1/pkgs}"
export XDG_CACHE_HOME="$(mktemp -d)"
./check.sh --vm
```

### Manual desktop checks

Use a private desktop. Capture two areas with **+**. Move the stack to each corner.
Draw on one image and save it. Undo the stroke and copy the result.
Check that the other image keeps its original pixels.

## Agent CLI results

The Linux release passed 11 native tests and 9 pure tests in the VM.
The X11 test produced identical PNGs for a region and a mouse selection.
On a private Sway desktop, the Wayland region matched the reference pixels without an X display.
Wine 10 passed the Windows region and error checks. Native Windows and macOS still need runtime tests.

On Ubuntu 26.04 x64, the median time was 5.04 ms for a 320 × 180 region and 40.72 ms for the full screen.
The test used a 1920 × 1080 Xvfb display with its retro pattern and a temporary memory file system.
Each case used three warmup runs and 25 timed runs of the release binary.
Timing included process startup, capture, PNG output, JSON and exit. Times depend on the desktop and image content.

## Earlier Bloodshot 0.3.0 results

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

### Linux timing

A test selected a 960 × 600 area on a 3840 × 2160 Xvfb desktop.
The timer started before the test sent the mouse release.
It stopped when the preview toolbar appeared in the bottom right corner.
The median was 7.03 ms over ten trials. Individual times ranged from 6.60 to 7.85 ms.
This measurement excludes startup and screen capture. It does not measure physical display latency.
