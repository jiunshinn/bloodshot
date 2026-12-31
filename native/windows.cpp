#include <QtCore/QRect>
#include <QtCore/QList>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>

static BOOL CALLBACK collect(HWND win, LPARAM param) {
    if (!IsWindowVisible(win) || IsIconic(win) || win == GetShellWindow()) return TRUE;
    DWORD cloaked = 0;
    DwmGetWindowAttribute(win, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    if (cloaked) return TRUE;
    RECT r;
    if (FAILED(DwmGetWindowAttribute(win, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))) &&
        !GetWindowRect(win, &r)) return TRUE;
    if (r.right > r.left && r.bottom > r.top)
        reinterpret_cast<QList<QRect> *>(param)->append(QRect(r.left,r.top,r.right-r.left,r.bottom-r.top));
    return TRUE;
}
#elif defined(__linux__)
#include <X11/Xlib.h>
#include <cstdio>
static int vanished(Display *, XErrorEvent *) { return 0; }
#endif

// Called after Qt has flushed the hide request. A compositor can still have
// frames in flight, whereas a bare X server has finished by this point.
bool desktopSettled() {
#ifdef _WIN32
    return SUCCEEDED(DwmFlush());
#elif defined(__linux__)
    Display *d = XOpenDisplay(nullptr);
    if (!d) return false;
    char name[48];
    std::snprintf(name,sizeof name,"_NET_WM_CM_S%d",DefaultScreen(d));
    Atom compositor = XInternAtom(d,name,True);
    bool ready = compositor == None || XGetSelectionOwner(d,compositor) == None;
    XCloseDisplay(d);
    return ready;
#else
    return false;
#endif
}

// Return visible window bounds in physical pixels, front to back.
QList<QRect> windowRects() {
    QList<QRect> result;
#ifdef _WIN32
    EnumWindows(collect,reinterpret_cast<LPARAM>(&result));
#elif defined(__linux__)
    Display *d = XOpenDisplay(nullptr);
    if (!d) return result;
    auto previous = XSetErrorHandler(vanished);
    Window root, parent, *children = nullptr;
    unsigned count = 0;
    if (XQueryTree(d, DefaultRootWindow(d), &root, &parent, &children, &count)) {
        for (unsigned i = count; i > 0; --i) {
            XWindowAttributes attr;
            if (XGetWindowAttributes(d, children[i-1], &attr) &&
                attr.map_state == IsViewable && attr.c_class == InputOutput && attr.width > 8 && attr.height > 8)
                result.append(QRect(attr.x,attr.y,attr.width,attr.height));
        }
    }
    if (children) XFree(children);
    XCloseDisplay(d);
    XSetErrorHandler(previous);
#endif
    return result;
}
