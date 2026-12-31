#include "host.hpp"
#include <QtSvg/QSvgRenderer>
#include <QtGui/QFontDatabase>
#include <QtGui/QScreen>
#include <QtGui/QMouseEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QWindow>
#include <QtCore/QMimeData>
#include <QtWidgets/QToolTip>
#include <algorithm>
#include <cstring>

Host *host = nullptr;

bool DesktopApplication::event(QEvent *e) {
    if (host && e->type() == QEvent::Quit) {
        // The desktop's Quit command must ask about unsaved edits even in tray mode.
        host->win.post({QuitRequest});
        return true;
    }
    return QApplication::event(e);
}

#ifdef _WIN32
#define SL_EXPORT __declspec(dllexport)
#else
#define SL_EXPORT __attribute__((visibility("default")))
#endif
extern "C" SL_EXPORT const SlDesktop *sl_desktop_v1(size_t size) {
    static const SlDesktop api = {
#define SL(result, name, args, call) ui_##name,
#include "api.def"
#undef SL
    };
    return size == sizeof api ? &api : nullptr;
}

QFont face(double px, int weight) {
    QFont font(host->font);
    font.setPixelSize(qMax(1, qRound(px)));
    font.setWeight(static_cast<QFont::Weight>(weight));
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}

Host::Host(bool batch) {
    app.setApplicationName("Bloodshot");
    app.setOrganizationName("Bloodshot");
    app.setDesktopFileName("app.bloodshot.Bloodshot");
    app.setQuitOnLastWindowClosed(false);
    if (batch) {
        font = app.font().family();
        return;
    }
    QPixmap icon(128, 128);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    QSvgRenderer(QString(":/logo.svg")).render(&painter);
    painter.end();
    app.setWindowIcon(QIcon(icon));
    const int id = QFontDatabase::addApplicationFont(":/InterVariable.ttf");
    const auto fonts = QFontDatabase::applicationFontFamilies(id);
    font = fonts.isEmpty() ? app.font().family() : fonts.first();
    jobs.setMaxThreadCount(2);
    jobs.setExpiryTimeout(5000);
}
Host::~Host() {
    if (ocr && ocr->state() != QProcess::NotRunning) {
        ocr->disconnect();
        ocr->kill();
        ocr->waitForFinished();
    }
    jobs.waitForDone();
    session.reset();
    previews.reset();
    for (auto *w : app.topLevelWidgets())
        if (w != &win && w->property("bloodshotPin").toBool()) delete w;
}

int Host::fail(const QString &reason) {
    if (painter) failedDraw = true;
    buffer = reason;
    return -1;
}

int Host::keep(QImage image) {
    if (image.isNull() || !validSize(image.width(), image.height()))
        return fail("The image is empty or exceeds the 64 MP limit.");
    image.setDevicePixelRatio(1);
    images.insert(++counter, std::move(image));
    return counter;
}

CanvasWindow::CanvasWindow() {
    setWindowTitle("Bloodshot");
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    setAcceptDrops(true);
    wake.setSingleShot(true);
    tip.setSingleShot(true);
    connect(&wake, &QTimer::timeout, this, [this] { post({Wake}); });
    connect(&tip, &QTimer::timeout, this, [this] {
        if (!hint.isEmpty() && underMouse() && !QApplication::mouseButtons())
            QToolTip::showText(QCursor::pos(), hint, this);
    });
}

void CanvasWindow::showImage(int w, int h) {
    auto *target = isVisible() ? screen() : QGuiApplication::screenAt(QCursor::pos());
    if (!target) target = QGuiApplication::primaryScreen();
    const QRect available = target->availableGeometry();
    const QSize limit = (available.size() - QSize(32,72)).expandedTo(QSize(320,240));
    if (isMaximized()) showNormal();
    setMinimumSize(QSize(620,320).boundedTo(limit));
    const QSize desired(qBound(620,w+24,1200), qBound(350,h+120,860));
    resize(desired.boundedTo(limit));
    move(available.center() - rect().center());
    show();
    raise();
    activateWindow();
    post({Resize, 0, 0, 0, double(width()), double(height())});
}

void CanvasWindow::post(SlEvent e, const QString &s) {
    if ((e.kind == Resize || e.kind == Motion) && !pending.isEmpty()
        && pending.last().event.kind == e.kind && (e.kind != Motion || e.key == 0))
    {
        if (e.kind == Resize) e.data |= pending.last().event.data;
        pending.last() = {e, s};
    }
    else pending.enqueue({e, s});
    if (waiting) waiting->quit();
}

void CanvasWindow::paintEvent(QPaintEvent *e) {
    QPainter p(this);
    p.setClipRegion(e->region());
    if (surface.isNull() || surface.deviceIndependentSize() != QSizeF(size()))
        p.fillRect(rect(), QColor("#17181b"));
    if (!surface.isNull()) p.drawImage(QPointF(0,0), surface);
}

void CanvasWindow::resizeEvent(QResizeEvent *e) {
    post({Resize, 0, 0, 0, double(e->size().width()), double(e->size().height())});
}
void CanvasWindow::closeEvent(QCloseEvent *e) {
    e->ignore();
    post({Close});
}
void CanvasWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() && e->mimeData()->urls().value(0).isLocalFile())
        e->acceptProposedAction();
}
void CanvasWindow::dropEvent(QDropEvent *e) {
    for (auto url : e->mimeData()->urls().mid(0, 8))
        if (url.isLocalFile()) post({FileDrop}, url.toLocalFile());
    e->acceptProposedAction();
}

static int modifiers(Qt::KeyboardModifiers m) {
    return (m.testFlag(Qt::ControlModifier) ? 1 : 0) |
           (m.testFlag(Qt::ShiftModifier) ? 2 : 0) |
           (m.testFlag(Qt::AltModifier) ? 4 : 0);
}

bool CanvasWindow::event(QEvent *e) {
    switch (e->type()) {
    case QEvent::MouseButtonPress: case QEvent::MouseButtonDblClick:
    case QEvent::MouseButtonRelease: case QEvent::MouseMove: {
        auto *m = static_cast<QMouseEvent *>(e);
        int kind = e->type() == QEvent::MouseMove ? Motion :
                   e->type() == QEvent::MouseButtonPress ? Press :
                   e->type() == QEvent::MouseButtonDblClick ? DoublePress : Release;
        post({kind, kind == Motion ? int(m->buttons()) : int(m->button()), modifiers(m->modifiers()), 0,
              m->position().x(), m->position().y()});
        return true;
    }
    case QEvent::Wheel: {
        auto *w = static_cast<QWheelEvent *>(e);
        post({Wheel, 0, modifiers(w->modifiers()), 0, w->position().x(), w->position().y(),
              w->pixelDelta().isNull() ? w->angleDelta().y() / 120.0 : w->pixelDelta().y() / 70.0});
        return true;
    }
    case QEvent::KeyPress: {
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->isAutoRepeat() && (k->key() < Qt::Key_Left || k->key() > Qt::Key_Down)) return true;
        post({Key, k->key(), modifiers(k->modifiers())});
        return true;
    }
    case QEvent::Leave: post({Leave}); break;
    case QEvent::WindowActivate: post({Activated}); break;
    case QEvent::ScreenChangeInternal:
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    case QEvent::DevicePixelRatioChange:
#endif
        post({Resize, 0, 0, 1, double(width()), double(height())});
        break;
    default: break;
    }
    return QWidget::event(e);
}

int32_t ui_open(int32_t batch) {
#ifdef Q_OS_LINUX
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        if (batch == 2) qputenv("QT_QPA_PLATFORM","offscreen");
        else if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
            return -1;
        // Some Wayland desktops prohibit positioning ordinary top-level windows.
        // XWayland can position a tool window. Screenshots still use the portal.
        else if (!batch && !qEnvironmentVariableIsEmpty("DISPLAY") &&
                 qEnvironmentVariable("XDG_SESSION_TYPE") == "wayland")
            qputenv("QT_QPA_PLATFORM","xcb;wayland");
    }
#endif
    host = new Host(batch != 0);
    if (!batch) useTheme(host->app);
    return 0;
}
void ui_stop() { delete host; host = nullptr; }
void ui_show(int32_t w, int32_t h) { host->win.showImage(w,h); }
void ui_hide() {
    host->win.hide();
    host->win.backing = {};
    host->win.surface = {};
    host->win.tip.stop();
    QToolTip::hideText();
}
int32_t ui_tray(SlBytes labels, size_t n) {
    host->tray.reset();
    host->trayMenu.reset();
    if (!n) return 0;
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return -1;
    host->tray = std::make_unique<QSystemTrayIcon>(host->app.windowIcon());
    host->trayMenu = std::make_unique<QMenu>();
    int index = 0;
    for (const auto &item : utf(labels,n).split('\n')) {
        if (item.isEmpty()) { host->trayMenu->addSeparator(); continue; }
        auto *action = host->trayMenu->addAction(item);
        QObject::connect(action,&QAction::triggered,&host->win,[index] {
            host->win.post({TrayAction,index});
        });
        ++index;
    }
    host->tray->setToolTip("Bloodshot");
    host->tray->setContextMenu(host->trayMenu.get());
#ifndef Q_OS_MACOS
    QObject::connect(host->tray.get(), &QSystemTrayIcon::activated, &host->win, [](auto reason) {
        if (reason == QSystemTrayIcon::Trigger) host->win.post({TrayAction,0});
    });
#endif
    host->tray->show();
    return 1;
}
void ui_title(SlBytes s, size_t n) { host->win.setWindowTitle(utf(s,n)); }

void ui_next(SlEvent *e) {
    auto &win = host->win;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // Qt clears pending Quit events when it enters a local event loop.
    QCoreApplication::sendPostedEvents(qApp, QEvent::Quit);
    if (win.pending.isEmpty()) {
        QEventLoop loop;
        win.waiting = &loop;
        while (win.pending.isEmpty()) {
            // Once Qt ends the session it rejects new loops. Do not spin.
            if (loop.exec() < 0 && win.pending.isEmpty()) {
                win.waiting = nullptr;
                *e = {SessionEnded};
                return;
            }
        }
        win.waiting = nullptr;
    }
    const auto entry = win.pending.dequeue();
    host->buffer = entry.text;
    *e = entry.event;
    if (e->kind == CaptureRequest && e->x > 0) host->corner = int(e->x);
    if (e->kind == Motion && e->key != 0 && !win.pending.isEmpty() && win.pending.head().event.kind == Motion)
        e->data = 1;
}

void ui_wake(int32_t ms) { host->win.wake.start(ms); }
void ui_cursor(int32_t shape, SlBytes s, size_t n) {
    auto &win = host->win;
    const auto cursor = shape == 1 ? Qt::PointingHandCursor : shape == 2 ? Qt::CrossCursor :
                        shape == 3 ? Qt::OpenHandCursor : shape == 4 ? Qt::ClosedHandCursor :
                        shape == 5 ? Qt::SizeAllCursor : shape == 6 ? Qt::IBeamCursor : Qt::ArrowCursor;
    if (win.cursor().shape() != cursor) win.setCursor(cursor);
    QString text = utf(s,n);
    if (text != win.hint) {
        QToolTip::hideText();
        win.tip.stop();
        win.hint = text;
        if (!text.isEmpty()) win.tip.start(500);
    }
}
uint64_t ui_read(uint8_t *out, size_t n) {
    const QByteArray data = host->buffer.toUtf8();
    if (size_t(data.size()) > n) return 0;
    if (data.size()) std::memcpy(out, data.constData(), data.size());
    return data.size();
}
int32_t ui_width(int32_t id) { return id ? host->images.value(id).width() : host->win.width(); }
int32_t ui_height(int32_t id) { return id ? host->images.value(id).height() : host->win.height(); }
void ui_release(int32_t id) {
    host->protectedImages.remove(id);
    host->images.remove(id);
#ifdef BLOODSHOT_XCB_SHM
    discardUnusedPixels();
#endif
}
