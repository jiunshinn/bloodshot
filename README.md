# Bloodshot

Capture an area. Keep the screenshot in a corner. Click it to draw.

Bloodshot runs locally. All application code is Blood. It uses the official Blood `image` package and calls desktop APIs directly.

[Capture from an agent or script](#agents-and-scripts) · [Build](#build) · [Work on the code](AGENTS.md)

[![Select an area, underline a task, and add a second screenshot to the stack](docs/demo.gif)](docs/bloodshot.mp4)

[Watch the demo (MP4)](docs/bloodshot.mp4)

## Capture

Start Bloodshot. Drag across the screen and release the mouse button.
Press **Enter** to capture the screen or **Esc** to cancel.

![Two screenshots in the bottom right corner](docs/stack.png)

The controls below each preview let you **capture again**, **copy**, **save**, **draw**, or **dismiss**, from left to right.
Drag a preview to any corner. Bloodshot remembers the position.

A stack holds up to eight screenshots. Scroll to see older captures.
Use **+** for another area. On Linux, you can also run `bloodshot` again while the stack is visible.

## Draw

Click a preview and choose red, blue, or yellow. Drag to draw.
Select the curved arrow to undo a stroke.
Select the green check mark to return to the stack.

![A red underline on the captured checklist](docs/draw.png)

**Save** writes a PNG to your Pictures folder. Set `BLOODSHOT_DIR` to change the folder.
Bloodshot keeps unsaved previews in memory until you dismiss them or quit.
Your desktop portal can also create a screenshot file. Your clipboard manager can keep copies.

## Agents and scripts

Use the built executable to save one PNG and exit. This command skips the preview and clipboard.

```sh
./bloodshot -o capture.png --region 40,80,320,180 --json
```

```json
{"ok":true,"path":"capture.png","width":320,"height":180}
```

Use `--region X,Y,WIDTH,HEIGHT` for a rectangle in source pixels. Count from zero at the top left.
Omit `--region` to save the full screen. Use a new file in an existing directory.
Prefix a file name that starts with a hyphen with `./`.
Bloodshot rejects a region that extends outside the image. It never expands a failed request to the full screen.

With `--json`, read one JSON object from stdout. Exit code 0 indicates success.
Resolve a relative `path` from the directory where you ran the command.
On failure, Bloodshot exits with code 1 and returns `ok: false`, an `error` code and a `message`.
The codes are `invalid_arguments`, `out_of_bounds`, `file_exists`, `capture_failed` and `save_failed`.

X11 and Windows read the requested rectangle directly. Windows uses the top left of the virtual desktop.
On macOS and Wayland, Bloodshot crops the image after capture.
The OS can ask for permission. The Wayland portal can keep a full screenshot.

The [Bloodshot skill](.agents/skills/bloodshot-screenshot/SKILL.md) uses this CLI without a server or extra runtime.
In Codex, invoke `$bloodshot-screenshot` from this checkout.
To use it in another project, put `bloodshot` on `PATH` and copy the skill directory into that project's `.agents/skills/`.

## Build

Install [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) with its matching `std-store`.
Use Clang 16 or later for native builds.

Clone the repository and open the project directory.

```sh
git clone https://github.com/jiunshinn/bloodshot.git
cd bloodshot
blood pkg fetch
```

| System | Requirements |
| --- | --- |
| Linux x64 | X11, GLib and libportal 0.7 or later. Wayland uses the desktop screenshot portal and XWayland for the overlay. |
| Windows x64 | Windows SDK and the Blood native toolchain. Tests used Wine 10. |
| macOS 15.2 or later | Xcode command line tools and screen recording permission. The experimental backend captures the primary display. |

On Ubuntu 26.04, install the development tools with `sudo apt install clang libx11-dev libportal-dev libglib2.0-dev`.

Run the native tests and build the app.

```sh
blood --frozen test --engine native
blood --frozen build --release -o bloodshot
./bloodshot --help
```

On Windows, use `blood build --release -o bloodshot.exe` and run `.\bloodshot.exe`.

On Linux and macOS, `./check.sh` runs the [local checks](docs/verification.md#local-checks) and builds `build/bloodshot`.
Use `./check.sh --vm` for pure tests without native tools. Use `./run.sh` to build and start the app.

| Command | Action |
| --- | --- |
| `bloodshot` | Select an area. |
| `bloodshot --screen` | Put a screen capture in the stack. |
| `bloodshot --corner top-left` | Choose the preview corner and select an area. |
| `bloodshot -o capture.png` | Save the screen to a new file and exit. |
| `bloodshot --help` | Show command options. |

Assign a desktop shortcut to the full path of the executable.

[Design and source research](docs/architecture.md) · [Test results](docs/verification.md)

## License

Bloodshot uses the [MIT License](LICENSE).
