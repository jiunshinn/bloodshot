# Design references

| Tool | Useful feature | Bloodshot design |
| --- | --- | --- |
| [CleanShot X](https://cleanshot.com/features) | Quick Access Overlay | Keep a small preview in a corner. Put Copy and Save on the preview. |
| [ScreenshotX](https://screenshotx.com/) | Quick captures and color sampling | Start with an area selection. Keep the color picker in the optional drawing tools. |
| [Flameshot](https://flameshot.org/) | Direct area selection and drawing | Show dimensions during selection. Give each tool a key. |
| [ShareX](https://getsharex.com/) | Command line capture and OCR | Accept desktop shortcut commands. Run text recognition locally. |

## Platform choices

[Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) supplies the compiler and standard library.
The Blood desktop package uses a [Linux stub](https://github.com/anomalyco/blood/tree/v0.0.28/pkg/ui/desktop) for some system services.
Bloodshot uses Qt 6 for native windows, image buffers, clipboard access, and file dialogs.

[QScreen](https://doc.qt.io/qt-6/qscreen.html#grabWindow) distinguishes device pixels from logical screen coordinates.
The [Wayland screenshot portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html) lets the desktop control access.
