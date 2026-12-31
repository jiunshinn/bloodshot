# Bloodshot

Capture an area. Keep the screenshot in a corner. Click it to draw.

Bloodshot runs locally. All application code is Blood. It uses the official Blood `image` package and calls desktop APIs directly.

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

## Build

Install [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) and its native build tools.

Clone the repository and open the project directory.

```sh
git clone https://github.com/jiunshinn/bloodshot.git
cd bloodshot
```

| System | Requirements |
| --- | --- |
| Linux x64 | X11, GLib and libportal 0.7 or later. Wayland uses the desktop screenshot portal and XWayland for the overlay. |
| Windows x64 | Windows SDK and the Blood native toolchain. Tests used Wine 10. |
| macOS 15.2 or later | Xcode command line tools and screen recording permission. The experimental backend captures the primary display. |

On Ubuntu 26.04, install the development libraries with `sudo apt install libx11-dev libportal-dev libglib2.0-dev`.

Run the tests, then build and start the app.

```sh
blood test --engine native
blood build --release -o bloodshot
./bloodshot
```

On Windows, use `blood build --release -o bloodshot.exe` and run `.\bloodshot.exe`.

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
