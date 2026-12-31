# Bloodshot

Take a screenshot. Keep it in a corner. Click it only if you want to draw.

Bloodshot runs locally on Linux, macOS and Windows. It uses Blood and Qt 6.

[![Select an area, open its preview, underline a task and return to the corner](docs/demo.gif)](docs/bloodshot.mp4)

[Watch the full demo (MP4)](docs/bloodshot.mp4)

## Capture

Start Bloodshot and drag over an area. Release the mouse button to take the screenshot.
Press **Esc** to cancel. The app returns you to your work.

- Move the pointer over a preview to **Copy**, **Save**, or **Dismiss** it.
- Use **+** to capture another area. Use **…** to capture a window or screen.
- Drag a preview to another corner. The whole stack moves with it.
- You can also right-click a preview and select **Preview corner**. Bloodshot remembers this choice.
- Use the mouse wheel or click the counter to reach older screenshots.

![Bloodshot shows two screenshots and quick actions in the bottom right corner](docs/stack.png)

The newest screenshot sits nearest the chosen corner. The default is bottom right.
Previews stay until you dismiss them or quit. Bloodshot hides them during the next capture.
A session holds up to eight screenshots and 128 million source pixels.
When it fills up, dismiss an image to make room.

## Draw only when needed

Click a screenshot to open the pen. Draw directly on the image. Select **Done** to return to the corner.
Reopen the image to change or undo your marks. Press **?** in the drawing window to see all shortcuts.

![A pen underline on the original screenshot](docs/draw.png)

**Done** keeps the changes in memory. Use **Save** for a file or **Copy** for the clipboard.
Bloodshot keeps the original size unless you crop or resize the image.
Use the solid cover tool (**B**) for private details. Pixelation alone can leave details visible.

## Start the app

Extract the [desktop package](docs/build.md). Open `Bloodshot.app` on macOS or `bloodshot.exe` on Windows.
Run `./bloodshot` on Linux. For a source checkout, [install the build tools](docs/build.md#build-from-source) and run `./run.sh`.

| Shortcut command | Action |
| --- | --- |
| `bloodshot` | Select an area now. |
| `bloodshot --window` | Select a window. |
| `bloodshot --screen` | Capture the screen. |
| `bloodshot --area --copy` | Also copy this capture. |
| `bloodshot --tray` | Keep the app ready in the system tray. |
| `bloodshot --sample` | Try a preview without capturing your desktop. |

Assign your preferred desktop shortcut to the full path of the executable.
Run the command again to add a capture to the same stack.
On Windows and X11, press **Space** in the selector to switch between area and window.
Press **3** there for the screen. macOS and Wayland use system capture controls.

## Local storage

Bloodshot has no account, upload, or analytics service. It keeps the working images in memory.
It writes a screenshot file only when you save or request an output path.
Your desktop capture service can create temporary or saved files under its own rules.
Your system clipboard manager can also keep copies.

[Setup and platform details](docs/build.md) · [Commands](docs/commands.md) · [Test results](docs/verification.md) · [Blood and desktop code](docs/architecture.md) · [References](docs/references.md) · [Components](docs/components.md)
