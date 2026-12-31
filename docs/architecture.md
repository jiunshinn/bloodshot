# Implementation

## Blood application

The program starts in `src/main.blood`. Blood owns the command line, editor state, layout, interaction, history, and composition.
The application requests the Blood environment and standard I/O capabilities. It uses an explicit foreign function interface for desktop services.

| Module | Responsibility |
| --- | --- |
| `cli`, `main` | Validate arguments before requesting a capture. Load, edit, and export in order. |
| `document`, `geometry` | Store image coordinates, annotations, view transforms, and reversible edits. |
| `editor`, `pointer`, `keys` | Handle selection, drawing, movement, zoom, and key commands. |
| `actions`, `events` | Coordinate documents, capture, tray mode, clipboard, and worker results. |
| `previews` | Match each action to its screenshot. Manage the stack, dirty drawings, and the memory limit. |
| `interface`, `workspace`, `palette`, `painting` | Define the drawing controls. Render marks and output pixels. |
| `stitch`, `trim` | Compare page edges and scan for uniform margins. |
| `desktop` | Declare the calls and data types shared with the desktop library. |

The C loader in `native/load.c` resolves the library beside the executable. It checks the interface size before the first call.
`native/api.def` supplies the function table and wrappers. Keep those signatures consistent with `src/desktop.blood`.
Qt 6 supplies native windows, text layout, drawing primitives, file codecs, and system dialogs.
The command-line help and version commands work before the app loads Qt.

## Corner previews

The default command starts area selection. Blood stores each result in a separate document.
The preview window in `native/preview.cpp` uses reduced images. It accepts pointer actions without requesting keyboard focus.
Its input mask lets clicks between screenshots reach the window underneath.
The newest image stays nearest the selected edge. Dragging or choosing a menu item saves the corner in local settings.

Blood tracks the last displayed revision for each image. It redraws only changed previews.
A failed update leaves the drawing window open. This prevents display of an earlier image without its new privacy cover.

A local socket in `native/session.cpp` lets repeated shortcuts use the running app.
The request holds a mode, delay, corner and flags. It carries no pixels or file paths.
A separate file capture asks the running app to hide the stack. Closing that connection restores the stack.

## Capture

- On X11, a local single display can use a shared pixel buffer. The app checks the visual and buffer format first.
- On X11 and Windows, Qt can capture each display. The selector freezes all displays before it shows an overlay.
- The screen command uses the display under the pointer on X11 and Windows. A window selection includes visible pixels on one display.
- Wayland capture goes through the [desktop screenshot portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html).
  Bloodshot requests a specific target when the portal advertises it. Otherwise the desktop supplies its normal chooser.
- On macOS, Bloodshot calls the system `screencapture` tool. Full screen uses the main display. The system handles interactive selection.

The app hides both the stack and the drawing window before a new capture. A pinned copy remains a separate window.
The image uses physical pixels. The layout uses logical coordinates. The selector maps the drag endpoints before computing the rectangle.

On X11, Bloodshot can reuse a shared buffer for five seconds. It checks ownership before every write.
A screenshot, clipboard image, or save worker can still own a reference. In that case the app allocates a separate buffer.
After an area selection, the app clears the unused full-screen pixels.

## Drawing and privacy

The app waits for desktop events when idle. It keeps each pen point but can draw once for a burst of moves.
A cache holds the visible canvas for a source, revision, viewport, and window size. Live marks draw over this cache.
A change to the display scale invalidates the backing image. Export always uses source pixels.

Undo stores the inverse edit. Redo restores the earlier revision. Branches get new revision numbers.
A worker saves the submitted revision. Later edits remain unsaved even if the worker finishes after them.
The app limits the source images and the protected image cache separately.

Solid covers have two passes. Bloodshot masks source pixels before scaling or pixelation. It draws the covers again above the remaining marks.
The picker returns the cover color for a hidden pixel. Undo can restore the original until the image closes.
Use a new image for a flattened copy. Images already in the clipboard, a file, or a pin do not follow later changes.

A join uses rendered images at their full canvas width. Output resizing applies to the final export.
The overlap search compares samples from up to 32 columns. A prefix table finds matching rows.
Before discarding any rows, Bloodshot checks every pixel in strips. Short or nearly uniform matches keep both images.
A manual overlap skips exactly the chosen rows without matching.

The file command writes to a temporary file in the destination directory. It publishes the result only after a successful encode.
The editor uses a save dialog and an atomic file replacement. PNG can use libdeflate for images up to 16 megapixels.
Qt provides the fallback encoder and the JPEG and WebP codecs. OCR sends a full-resolution flat image to a local Tesseract process.
