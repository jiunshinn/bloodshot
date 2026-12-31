# Capture commands

Run the executable from its folder. On Linux, replace `bloodshot` with `./bloodshot`.
On macOS, use `Bloodshot.app/Contents/MacOS/bloodshot`. In a source checkout, use `./run.sh`.

| Command | Result |
| --- | --- |
| `bloodshot --corner top-left` | Select an area and put the stack at the top left for this session. |
| `bloodshot --area --delay 3` | Start the selector after three seconds. |
| `bloodshot --screen --copy` | Show the preview and copy the screen. |
| `bloodshot --window --edit` | Open the pen after a window capture. |
| `bloodshot --tray --copy` | Keep the tray active and copy each new capture. |
| `bloodshot --paste` | Preview the clipboard image. |
| `bloodshot notes.png` | Preview an image from disk. |
| `bloodshot --sample --edit` | Try the pen on the included sample. |
| `bloodshot --screen -o report.png` | Write a new file and exit. |
| `bloodshot --help` | List all arguments. |

Use `top-left`, `top-right`, `bottom-left`, or `bottom-right` with `--corner`.
To change the default, drag the stack or use the preview menu.
The tray needs a desktop that supports tray icons. Without a tray, Bloodshot starts an area capture.

## Optional file operations

```sh
bloodshot notes.png --crop 10,20,1024,640 --redact 140,90,230,40 -o copy.png
bloodshot top.png --append middle.png --append bottom.png -o combined.png
bloodshot notes.png --trim --width 900 -o smaller.jpg
```

- Use source pixels for crop and cover coordinates. Give the left edge, top edge, width, and height in that order.
- Repeat `--redact` for more covers. Bloodshot applies covers before output scaling.
- Join images of the same width. Bloodshot checks for identical rows at each join. Use `--overlap 0` to keep all rows.
- Use PNG, JPEG, or WebP. File export preserves the aspect ratio. JPEG uses white for transparent pixels.
- The command line refuses to overwrite a file. A canceled command-line selection returns status 2.
- Use `--ocr` for local text recognition or `--pin` for a separate floating copy.
- File operations, explicit drawing sessions, and the system clipboard can use separate processes. Regular capture commands share one stack.

## Keys in the drawing window

| Key | Action |
| --- | --- |
| P, A, R, H, T | Pen, arrow, rectangle, highlight, text |
| V, Delete | Select a mark, remove the selection |
| B, C | Cover private details, crop |
| 1, 2, 3 | Capture an area, window, screen |
| Ctrl+Z, Ctrl+Shift+Z | Undo, redo |
| Ctrl+C, Ctrl+S | Copy, save |
| Esc | Cancel the current action, clear a selection, or return to the stack |
| Ctrl+W, Ctrl+Q | Return to the stack, quit |
| ? | Show all shortcuts |

Use Command on macOS. Scroll to zoom. Drag with the middle mouse button to move the image.
