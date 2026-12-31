// Optional single-display X11 transport. The Wayland path never calls this file.
#include "host.hpp"
#include <QtGui/QScreen>
#include <xcb/xcb.h>
#include <xcb/shm.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstdlib>
#include <memory>

namespace {
struct Segment {
    uchar *data;
    size_t bytes;
    ~Segment() { if (data != MAP_FAILED) munmap(data, bytes); }
};
void dispose(void *arg) { delete static_cast<Segment *>(arg); }
template<typename T> auto reply(T *p) {
    return std::unique_ptr<T,decltype(&std::free)>(p,&std::free);
}
bool isRgb32(const xcb_setup_t *setup, const xcb_screen_t *screen) {
    if (screen->root_depth != 24 || setup->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST) return false;
    for (auto f = xcb_setup_pixmap_formats_iterator(setup); f.rem; xcb_format_next(&f))
        if (f.data->depth == 24 && f.data->bits_per_pixel != 32) return false;
    for (auto d = xcb_screen_allowed_depths_iterator(screen); d.rem; xcb_depth_next(&d)) {
        if (d.data->depth != 24) continue;
        for (auto v = xcb_depth_visuals_iterator(d.data); v.rem; xcb_visualtype_next(&v)) {
            if (v.data->visual_id == screen->root_visual)
                return v.data->_class == XCB_VISUAL_CLASS_TRUE_COLOR && v.data->red_mask == 0xff0000 &&
                       v.data->green_mask == 0x00ff00 && v.data->blue_mask == 0x0000ff;
        }
    }
    return false;
}

// Keep one X server allocation available during a burst of area selections.
// A QImage can outlive both the connection and the window that requested it.
class Reader final : public QObject {
    std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{nullptr,&xcb_disconnect};
    QTimer idle;
    xcb_shm_seg_t segment = 0;
    xcb_window_t root = 0;
    QImage buffer;
    bool hasPixels = false;
    void clear() {
        connection.reset();
        buffer = {};
        hasPixels = false;
    }
    bool prepare(QSize size) {
        clear();
        int n = 0;
        connection.reset(xcb_connect(nullptr,&n));
        auto *c = connection.get();
        if (!c || xcb_connection_has_error(c)) return false;
        auto *setup = xcb_get_setup(c);
        auto screens = xcb_setup_roots_iterator(setup);
        if (screens.rem != 1 || n || !isRgb32(setup,screens.data)) return false;
        root = screens.data->root;
        const int w = screens.data->width_in_pixels, h = screens.data->height_in_pixels;
        if (!validSize(w,h) || size != QSize(w,h)) return false;
        const auto v = reply(xcb_shm_query_version_reply(c,xcb_shm_query_version(c),nullptr));
        if (!v || (v->major_version == 1 && v->minor_version < 2)) return false;
        segment = xcb_generate_id(c);
        const uint32_t bytes = uint32_t(w)*h*4;
        auto alloc = reply(xcb_shm_create_segment_reply(c,xcb_shm_create_segment(c,segment,bytes,0),nullptr));
        if (!alloc || !alloc->nfd) return false;
        auto *fds = xcb_shm_create_segment_reply_fds(c,alloc.get());
        if (!fds) return false;
        auto mapping = std::make_unique<Segment>();
        mapping->bytes = bytes;
        mapping->data = static_cast<uchar *>(mmap(nullptr,bytes,PROT_READ | PROT_WRITE,MAP_SHARED,fds[0],0));
        for (int i=0; i<alloc->nfd; ++i) close(fds[i]);
        if (mapping->data == MAP_FAILED) return false;
        buffer = QImage(mapping->data,w,h,w*4,QImage::Format_RGB32,dispose,mapping.get());
        if (buffer.isNull()) return false;
        mapping.release();
        return true;
    }
public:
    Reader() {
        idle.setSingleShot(true);
        connect(&idle,&QTimer::timeout,this,[this] { clear(); });
    }
    void discard() {
        if (hasPixels && buffer.isDetached()) {
            buffer.fill(0xff000000u);
            hasPixels = false;
        }
    }
    QImage capture(QSize size) {
        // Never overwrite a capture still held by a preview, clipboard, pin or worker.
        if (buffer.size() != size || !buffer.isDetached()) {
            if (!prepare(size)) { clear(); return {}; }
        }
        const int w = size.width(), h = size.height();
        auto *c = connection.get();
        const auto cookie = xcb_shm_get_image(c,root,0,0,w,h,UINT32_MAX,XCB_IMAGE_FORMAT_Z_PIXMAP,segment,0);
        auto pixels = reply(xcb_shm_get_image_reply(c,cookie,nullptr));
        if (!pixels || pixels->size != uint32_t(w)*h*4 || pixels->depth != 24) {
            clear();
            return {};
        }
        // X11 leaves the top byte unspecified. Qt requires it to be opaque.
        auto *data = reinterpret_cast<uint32_t *>(buffer.bits());
        for (int i=0; i<w*h; ++i) data[i] |= 0xff000000u;
        hasPixels = true;
        idle.start(5000);
        return buffer;
    }
};
}

QImage sharedScreen(QScreen *screen) {
    if (!host->x11) host->x11 = std::make_unique<Reader>();
    return static_cast<Reader *>(host->x11.get())->capture(screen->size()*screen->devicePixelRatio());
}

void discardUnusedPixels() {
    if (host->x11) static_cast<Reader *>(host->x11.get())->discard();
}
