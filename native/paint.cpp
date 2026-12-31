#include "host.hpp"
#include <QtCore/QFile>
#include <QtGui/QPainterPath>
#include <QtGui/QColorSpace>
#include <QtSvg/QSvgRenderer>
#include <cstring>

static QPainter &paint() { return *host->painter; }
static void style(uint32_t fill, uint32_t stroke, double width) {
    auto &p = paint();
    p.setBrush(fill ? QBrush(colorOf(fill)) : Qt::NoBrush);
    p.setPen(stroke && width > 0 ? QPen(colorOf(stroke), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) : Qt::NoPen);
}
int32_t ui_begin(int32_t w, int32_t h) {
    if (host->painter) return host->fail("A drawing operation is still active.");
    host->failedDraw = false;
    if (host->timings) host->renderTime.start();
    host->paintingOutput = w > 0;
    if (w > 0) {
        if (!validSize(w, h)) return host->fail("The output exceeds the 64 MP size limit.");
        host->output = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
        if (host->output.isNull()) return host->fail("Cannot allocate the export image.");
        host->output.fill(Qt::transparent);
        host->painter = std::make_unique<QPainter>(&host->output);
    } else {
        auto &win = host->win;
        const auto dpr = win.devicePixelRatioF();
        const QSize size = win.size() * dpr;
        if (win.surface.size() != size || win.surface.devicePixelRatio() != dpr) {
            win.backing = QImage();
            win.surface = QImage(size, QImage::Format_RGB32);
            if (win.surface.isNull()) return host->fail("Cannot allocate the window surface.");
            win.surface.setDevicePixelRatio(dpr);
            win.surface.fill(QColor("#17181b"));
        }
        host->painter = std::make_unique<QPainter>(&win.surface);
    }
    paint().setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    return 1;
}
int32_t ui_end() {
    host->painter.reset();
    if (host->paintingOutput && host->failedDraw) {
        host->output = QImage();
        return -1;
    }
    if (host->timings)
        fprintf(stderr, "bloodshot.%s_ns %lld\n", host->paintingOutput ? "flatten" : "draw",
                static_cast<long long>(host->renderTime.nsecsElapsed()));
    if (host->paintingOutput) return host->keep(std::move(host->output));
    if (host->timings && host->captureTime.isValid()) {
        fprintf(stderr,"bloodshot.capture_ns %lld\n",static_cast<long long>(host->captureTime.nsecsElapsed()));
        host->captureTime.invalidate();
    }
    host->win.update();
    return 0;
}
static QRect physical(const SlRect *r) {
    auto dpr = host->win.surface.devicePixelRatio();
    return QRectF(qr(r).topLeft() * dpr, qr(r).size() * dpr).toAlignedRect();
}
void ui_snapshot(const SlRect *area) {
    auto &win = host->win;
    win.backing = win.surface.copy(physical(area));
}
int32_t ui_restore(const SlRect *area) {
    auto &win = host->win;
    const auto r = physical(area);
    if (win.backing.isNull() || r.size() != win.backing.size()) return 0;
    paint().drawImage(QPointF(r.topLeft()) / win.surface.devicePixelRatio(), win.backing);
    return 1;
}
void ui_push() { paint().save(); }
void ui_pop() { paint().restore(); }
void ui_transform(double x, double y, double k) {
    paint().translate(x,y);
    paint().scale(k,k);
}
void ui_clip(const SlRect *r, double radius) {
    if (radius <= 0) paint().setClipRect(qr(r), Qt::IntersectClip);
    else {
        QPainterPath path;
        path.addRoundedRect(qr(r), radius, radius);
        paint().setClipPath(path, Qt::IntersectClip);
    }
}
void ui_rect(const SlRect *r, double radius, uint32_t fill, uint32_t pen, double width) {
    style(fill, pen, width);
    if (radius > 0) paint().drawRoundedRect(qr(r), radius, radius);
    else paint().drawRect(qr(r));
}
void ui_ellipse(const SlRect *r, uint32_t fill, uint32_t pen, double width) {
    style(fill, pen, width);
    paint().drawEllipse(qr(r));
}
void ui_line(double x, double y, double x2, double y2, uint32_t pen, double width) {
    style(0, pen, width);
    paint().drawLine(QLineF(x, y, x2, y2));
}
void ui_path(const double *pts, size_t n, uint32_t c, double width, int32_t close) {
    if (n < 2) return;
    QPainterPath path(QPointF(pts[0],pts[1]));
    path.reserve(int(n/2));
    for (size_t i = 2; i+1 < n; i+=2) path.lineTo(pts[i],pts[i+1]);
    style(close ? c : 0, close ? 0 : c, width);
    if (close) path.closeSubpath();
    if (n == 2) paint().drawPoint(QPointF(pts[0],pts[1]));
    else paint().drawPath(path);
}
void ui_text(const SlRect *r, SlBytes s, size_t n, double px, int32_t weight, uint32_t c, int32_t align) {
    if (!n || r->w <= 0) return;
    auto &p = paint();
    p.setFont(face(px, weight));
    p.setPen(colorOf(c));
    const int flags = Qt::AlignVCenter | (align == 1 ? Qt::AlignHCenter : align == 2 ? Qt::AlignRight : Qt::AlignLeft);
    QString value = utf(s,n);
    if (align != 3) {
        QFontMetricsF fm(p.font());
        if (fm.horizontalAdvance(value) > r->w)
            value = fm.elidedText(value, Qt::ElideRight, r->w);
    }
    p.drawText(qr(r), flags | Qt::TextSingleLine, value);
}
double ui_measure(SlBytes s, size_t n, double px, int32_t weight) {
    return QFontMetricsF(face(px,weight)).horizontalAdvance(utf(s,n));
}
void ui_icon(const SlRect *r, SlBytes s, size_t n, uint32_t c) {
    drawIcon(paint(),qr(r),utf(s,n),c);
}
void drawIcon(QPainter &target, QRectF area, const QString &name, QRgb c) {
    const auto size = (area.size() * target.device()->devicePixelRatioF()).toSize();
    const QString key = name + QString("/%1/%2").arg(c).arg(size.width());
    if (!host->icons.contains(key)) {
        QFile f(name == "logo" ? ":/logo.svg" : ":/icons/" + name + ".svg");
        if (!f.open(QIODevice::ReadOnly)) return;
        auto bytes = f.readAll().replace("currentColor", colorOf(c).name().toUtf8());
        QSvgRenderer svg(bytes);
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        svg.render(&p);
        p.end();
        if (host->icons.size() > 512) host->icons.clear();
        host->icons.insert(key, pm);
    }
    const auto &pm = host->icons[key];
    target.drawPixmap(area, pm, pm.rect());
}
void ui_image(int32_t id, const SlRect *dst, const SlRect *src, int32_t block) {
    const auto it = host->images.constFind(id);
    if (it == host->images.cend() || qr(dst).isEmpty() || qr(src).isEmpty()) return;
    auto &p = paint();
    const auto &img = it.value();
    if (block > 0) {
        QRect region = qr(src).toAlignedRect().intersected(img.rect());
        if (region.isEmpty()) return;
        const QSize size(qMax(1,region.width()/block), qMax(1,region.height()/block));
        QImage small(size, QImage::Format_ARGB32_Premultiplied);
        if (small.isNull()) {
            host->fail("Cannot allocate the pixelation buffer.");
            p.fillRect(qr(dst), QColor("#121316"));
            return;
        }
        small.fill(Qt::transparent);
        QPainter q(&small);
        q.setRenderHint(QPainter::SmoothPixmapTransform);
        q.drawImage(small.rect(), img, region);
        q.end();
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(qr(dst), small);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    } else {
        const bool magnify = p.transform().m11() * dst->w / src->w > 1.1;
        if (magnify) p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(qr(dst), img, qr(src));
        if (magnify) p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    }
}

uint32_t ui_sample(int32_t id, int32_t x, int32_t y) {
    const auto it = host->images.constFind(id);
    if (it == host->images.cend() || !it->valid(x,y)) return 0;
    return it->pixelColor(x,y).rgba();
}
int32_t ui_masked(int32_t id, const double *boxes, size_t n, uint32_t color) {
    const auto image = host->images.value(id);
    if (image.isNull() || n%4 || qAlpha(color)!=255) return host->fail("Invalid privacy cover.");
    QList<QRect> areas;
    for (size_t i=0; i<n; i+=4) {
        const QRect r{int(boxes[i]),int(boxes[i+1]),int(boxes[i+2]),int(boxes[i+3])};
        areas.append(r.intersected(image.rect()));
    }
    auto *previous = host->protectedImages.object(id);
    if (previous && previous->boxes == areas && previous->color == color)
        return host->keep(previous->image);
    // Mask the source before any resampling. No mosaic or edge filter may use covered pixels.
    host->protectedImages.remove(id);
    QImage safe = image.convertToFormat(QImage::Format_ARGB32);
    QPainter painter(&safe);
    if (!painter.isActive()) return host->fail("Cannot allocate the protected image.");
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    for (auto r : areas) painter.fillRect(r,colorOf(color));
    painter.end();
    host->protectedImages.insert(id,new Host::Protected{areas,color,safe},safe.width()*safe.height());
    return host->keep(std::move(safe));
}
int32_t ui_extract(int32_t id, const SlRect *area) {
    const auto image = host->images.value(id);
    const auto bounds = qr(area).toAlignedRect();
    if (image.isNull() || bounds.isEmpty() || !image.rect().contains(bounds))
        return host->fail("Invalid image area.");
    // Native screen grabs can share their pixel buffer with a save, copy or pin.
    // For tagged files, copy the pixels alone so source comments stay private.
    if (image.textKeys().isEmpty() && !image.colorSpace().isValid())
        return host->keep(bounds == image.rect() ? image : image.copy(bounds));
    const auto pixels = image.convertToFormat(QImage::Format_ARGB32);
    if (pixels.isNull()) return host->fail("Cannot allocate the export image.");
    QImage clean(pixels.constBits(),pixels.width(),pixels.height(),pixels.bytesPerLine(),pixels.format());
    return host->keep(clean.copy(bounds));
}
int32_t ui_pixels(int32_t id, const SlRect *r, uint32_t *out, size_t n) {
    const auto it = host->images.constFind(id);
    const QRect area = qr(r).toAlignedRect();
    if (it == host->images.cend() || !it->rect().contains(area)
        || size_t(area.width()) * area.height() != n) return 0;
    const bool direct = it->format() == QImage::Format_RGB32 || it->format() == QImage::Format_ARGB32;
    // Trim requests small strips. Convert only this strip for indexed or high-depth sources.
    const QImage img = direct ? *it : it->copy(area).convertToFormat(QImage::Format_ARGB32);
    if (img.isNull()) return 0;
    for (int y = 0; y < area.height(); ++y)
        std::memcpy(out + size_t(y) * area.width(),
                    img.constScanLine(y + (direct ? area.y() : 0)) + (direct ? area.x()*4 : 0),
                    area.width() * 4);
    return 1;
}
