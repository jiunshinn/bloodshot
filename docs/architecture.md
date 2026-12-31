# How Bloodshot works

All application sources and unit tests are in [src](../src).
The [manifest](../package.blood) lists the allowed system symbols. The [lock file](../package.lock) pins Blood's image package.

- [session.blood](../src/session.blood) controls selection, preview order, corner placement and pen input.
- [canvas.blood](../src/canvas.blood) crops pixels and encodes PNG files.
- [render.blood](../src/render.blood) draws the controls and strokes. Marks use original pixel coordinates.
- [x11.blood](../src/x11.blood) uses Xlib. During selection, it restores the previous border and draws the new border.
- [portal.blood](../src/portal.blood) requests Wayland screenshots through libportal. It leaves the portal file in place.
- [windows.blood](../src/windows.blood) uses Win32 and GDI. It copies a device-independent bitmap to the clipboard.
- [macos.blood](../src/macos.blood) uses AppKit and ScreenCaptureKit. The capture callback retains the image until Blood reads the pixels.

## Research

[Blood Browser](https://github.com/context-dot-dev/blood-browser) renders web pages in memory.
Its [raster package](https://github.com/context-dot-dev/blood-browser/tree/main/pkg/raster) handles pixels and shapes.
Its [encoder](https://github.com/context-dot-dev/blood-browser/blob/main/pkg/paint/encode.blood) writes screenshots from those pixels.
Bloodshot follows the same separation between drawing and encoding.
Desktop capture also requires access to other applications' windows.

[Focus](https://github.com/quent-dev/focustracker/blob/main/package.blood) and [bsqlite Studio](https://github.com/lewis289/bsqlite-studio/blob/main/package.blood) use the official Blood UI package.
That [package](https://github.com/anomalyco/blood/blob/v0.0.28/pkg/ui/package.blood) includes native window hosts.
Direct OS calls give Bloodshot control over floating overlays, screen access and clipboard formats.

See the [interaction references](references.md) for the capture workflow.
