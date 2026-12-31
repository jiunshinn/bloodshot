#include "host.hpp"
#include <QtCore/QElapsedTimer>
#include <QtCore/QTemporaryDir>
#include <QtCore/QUuid>
#include <QtCore/QUrl>
#include <QtGui/QScreen>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QWindow>
#include <QtGui/QRegion>
#include <QtWidgets/QProgressDialog>
#include <vector>
#ifdef Q_OS_LINUX
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusInterface>
#include <QtDBus/QDBusReply>
#include <QtDBus/QDBusObjectPath>
#endif

namespace {
constexpr int Area = 1, WindowMode = 2, Screen = 3;

#ifdef Q_OS_LINUX
bool usesPortal() {
    return QGuiApplication::platformName().startsWith("wayland") ||
           (QGuiApplication::platformName() == "xcb" && qEnvironmentVariable("XDG_SESSION_TYPE") == "wayland");
}
class PortalResult final : public QObject {
    Q_OBJECT
public:
    QEventLoop loop;
    uint code = 2;
    QString uri;
    bool done = false;
public slots:
    void response(uint status, const QVariantMap &result) {
        done = true;
        code = status;
        uri = result.value("uri").toString();
        loop.quit();
    }
};

int portalCapture(int mode) {
    // A command-line capture can run before the first event loop. Let Qt
    // register the desktop app ID before this bus connection makes a request.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    auto bus = QDBusConnection::sessionBus();
    QString name = "org.freedesktop.portal.Desktop";
    QString path = "/org/freedesktop/portal/desktop";
    QString request = "org.freedesktop.portal.Request";
    QDBusInterface portal(name, path, "org.freedesktop.portal.Screenshot", bus);
    if (!portal.isValid()) return host->fail("The desktop screenshot portal is unavailable.");
    QString sender = bus.baseService().mid(1).replace('.', '_');
    const auto token = "bloodshot_" + QUuid::createUuid().toString(QUuid::Id128);
    QString handle = path + "/request/" + sender + "/" + token;
    PortalResult result;
    auto listen = [&](const QString &object) {
        return bus.connect(name, object, request, "Response", &result, SLOT(response(uint,QVariantMap)));
    };
    if (!listen(handle)) return host->fail("Cannot receive a response from the screenshot portal.");
    QVariantMap options{{"handle_token", token}, {"interactive", mode != Screen}};
    const uint target = mode == Area ? 4 : mode == WindowMode ? 2 : 1;
    if ((portal.property("AvailableTargets").toUInt() & target) != 0)
        options.insert("target", target);
    QDBusReply<QDBusObjectPath> reply = portal.call("Screenshot", QString(), options);
    if (!reply.isValid()) return host->fail("The desktop refused screen capture. Check screenshot permissions.");
    if (reply.value().path() != handle) {
        handle = reply.value().path();
        if (!listen(handle)) return host->fail("Cannot follow the screenshot portal request.");
    }
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &result.loop, &QEventLoop::quit);
    timeout.start(120000);
    if (!result.done) result.loop.exec();
    if (!result.done) {
        QDBusInterface(name,handle,request,bus).asyncCall("Close");
        return host->fail("The screenshot request timed out.");
    }
    if (result.code == 1) return 0;
    if (result.code != 0) return host->fail("Capture failed. Check the desktop screenshot permissions.");
    const QUrl url(result.uri);
    if (!url.isLocalFile() || !url.host().isEmpty())
        return host->fail("The portal did not return a local screenshot.");
    // The portal may return a persistent file owned by the user. Never delete it.
    return host->readImage(url.toLocalFile());
}
#endif

#ifdef Q_OS_MACOS
int macCapture(int mode) {
    QTemporaryDir privateDir;
    if (!privateDir.isValid()) return host->fail("Cannot create a temporary capture folder.");
    QStringList args{"-x", "-t", "png"};
    if (mode == WindowMode) args << "-i" << "-w" << "-o";
    if (mode == Area) args << "-i" << "-o";
    if (mode == Screen) args << "-m";
    QString path = privateDir.filePath("shot.png");
    QProcess proc;
    proc.start("/usr/sbin/screencapture", args << path);
    if (!proc.waitForStarted() || !proc.waitForFinished(-1))
        return host->fail("Cannot start macOS screen capture.");
    if (!QFileInfo::exists(path)) {
        if (mode != Screen && proc.readAllStandardError().trimmed().isEmpty()) return 0;
        return host->fail("Allow screen recording for Bloodshot in System Settings.");
    }
    return host->readImage(path);
}
#endif
}

bool desktopSettled();

#ifndef Q_OS_MACOS
QList<QRect> windowRects();
#ifdef BLOODSHOT_XCB_SHM
QImage sharedScreen(QScreen *screen);
#endif

static QImage grabScreen(QScreen *screen) {
#ifdef BLOODSHOT_XCB_SHM
    if (QGuiApplication::platformName() == "xcb" && QGuiApplication::screens().size() == 1) {
        auto image = sharedScreen(screen);
        if (!image.isNull()) return image;
    }
#endif
    return screen->grabWindow(0).toImage();
}

namespace {
class Selector;
struct Pick {
    QEventLoop loop;
    QImage output;
    QList<QRect> frames;
    QList<Selector *> screens;
    bool windows = false;
};

class Selector final : public QWidget {
    Pick &pick;
    QImage still;
    QPointF first, current;
    bool down = false;
    qreal ratio = 1;

    QRect selection() const {
        if (!pick.windows) {
            if (!down) return {};
            // Qt rounds the screen's *logical* size. Drag endpoints are native
            // pixel boundaries. Outward rounding would add a row or column.
            const auto a = (first * ratio).toPoint();
            const auto b = (current * ratio).toPoint();
            return QRect(qMin(a.x(),b.x()),qMin(a.y(),b.y()),
                         qAbs(a.x()-b.x()),qAbs(a.y()-b.y())).intersected(still.rect());
        }
        if (!rect().contains(current.toPoint())) return {};
        const auto origin = geometry().topLeft();
        const auto global = origin + (current * ratio).toPoint();
        for (const auto &frame : pick.frames)
            if (frame.contains(global)) return frame.translated(-origin).intersected(still.rect());
        return {};
    }

    QRectF local(const QRect &px) const {
        return {px.x()/ratio,px.y()/ratio,px.width()/ratio,px.height()/ratio};
    }
    QRectF magnifier() const {
        const int x = qRound(current.x()) + (current.x() > width()-120 ? -105 : 25);
        const int y = qRound(current.y()) + (current.y() > height()-120 ? -105 : 25);
        return {double(x),double(y),80,80};
    }
    QRect caption(const QRectF &r,int w) const {
        const int x = r.isEmpty() ? (width()-w)/2 : qBound(4,qRound(r.center().x())-w/2,qMax(4,width()-w-4));
        const int y = r.isEmpty() ? 28 : (r.top()>46 ? int(r.top())-44 : qMin(height()-40,int(r.bottom())+8));
        return {x,y,w,34};
    }
    QRegion decorations(const QRect &pixels) const {
        QRegion area(caption(local(pixels),qMin(600,width())).adjusted(-2,-2,2,2));
        if (!pick.windows) {
            area |= magnifier().toAlignedRect().adjusted(-2,-2,2,2);
            if (pixels.isEmpty()) {
                area |= QRect(qRound(current.x())-2,0,5,height());
                area |= QRect(0,qRound(current.y())-2,width(),5);
            }
        }
        return area;
    }
public:
    Selector(QScreen *screen, QImage image, Pick &p) :
        QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                 Qt::BypassWindowManagerHint), pick(p), still(std::move(image)) {
        pick.screens.append(this);
        setWindowTitle("Bloodshot • Select");
        if (qApp->platformName() == "xcb") setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_OpaquePaintEvent);
        setMouseTracking(true);
        setCursor(pick.windows ? Qt::PointingHandCursor : Qt::CrossCursor);
        setScreen(screen);
        setGeometry(screen->geometry());
        ratio = screen->devicePixelRatio();
        if (qAbs(still.width() - width()*ratio) > ratio)
            ratio = qreal(still.width()) / qreal(width());
        current = QCursor::pos() - geometry().topLeft();
        still.setDevicePixelRatio(1);
    }
    void paintEvent(QPaintEvent *) override {
        QElapsedTimer clock;
        if (host->timings) clock.start();
        QPainter p(this);
        p.drawImage(QRectF(0,0,still.width()/ratio,still.height()/ratio), still);
        const QRect pixels = selection();
        const QRectF r = local(pixels);
        p.fillRect(rect(), QColor(10,12,17,115));
        if (!r.isEmpty()) {
            p.drawImage(r, still, pixels);
            p.setPen(QPen(QColor("#ff724d"), 2));
            p.drawRect(r);
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            for (auto pt : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()})
                p.drawRect(QRectF(pt - QPointF(3,3), QSizeF(6,6)));
        } else if (!pick.windows) {
            p.setPen(QColor(255,255,255,130));
            p.drawLine(QPointF(0,current.y()), QPointF(width(),current.y()));
            p.drawLine(QPointF(current.x(),0), QPointF(current.x(),height()));
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.setFont(face(13, 550));
        const auto label = r.isEmpty()
            ? pick.windows ? QString("Click a window    ·    Space for area    ·    3 for screen    ·    Esc to cancel")
                           : QString("Drag an area    ·    Space for window    ·    3 for screen    ·    Esc to cancel")
            : QString("%1 × %2 px").arg(pixels.width()).arg(pixels.height());
        const int w = p.fontMetrics().horizontalAdvance(label) + 36;
        const QRect labelRect = caption(r,w);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(24,25,28,242));
        p.drawRoundedRect(labelRect,9,9);
        p.setPen(Qt::white);
        p.drawText(labelRect,Qt::AlignCenter,label);
        if (!pick.windows && rect().contains(current.toPoint())) {
            const auto glass = magnifier();
            const auto pixel = current * ratio;
            p.fillRect(glass, QColor("#16171a"));
            p.drawImage(glass, still, QRectF(pixel.x()-5,pixel.y()-5,10,10));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white,1));
            p.drawRect(glass);
            p.setPen(QPen(QColor("#ff7049"),2));
            p.drawRect(glass.adjusted(36,36,-36,-36));
        }
        if (host->timings)
            fprintf(stderr,"bloodshot.select_ns %lld\n",static_cast<long long>(clock.nsecsElapsed()));
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        const QRect before = selection();
        const auto previous = decorations(before);
        current = e->position();
        const QRect after = selection();
        if (pick.windows && before == after) return;
        // Preserve the still pixels shared by both selections. Only the changed
        // edges, crosshair, size caption and magnifier need to be painted.
        const auto a = local(before).toAlignedRect(), b = local(after).toAlignedRect();
        QRegion changed;
        if (!a.isEmpty()) changed |= a.adjusted(-6,-6,6,6);
        if (!b.isEmpty()) changed |= b.adjusted(-6,-6,6,6);
        const auto interior = a.intersected(b).adjusted(6,6,-6,-6);
        if (!interior.isEmpty()) changed -= interior;
        update(changed | previous | decorations(after));
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) { pick.loop.quit(); return; }
        current = first = e->position();
        down = true;
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (!down || e->button() != Qt::LeftButton) return;
        current = e->position();
        const auto pixels = selection();
        if (!pixels.isEmpty()) {
            if (host->timings) host->captureTime.start();
            pick.output = still.copy(pixels);
            pick.loop.quit();
        }
        down = false;
        update();
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_Escape) { pick.loop.quit(); return; }
        if (e->isAutoRepeat() || QApplication::mouseButtons()) return;
        if (e->key() == Qt::Key_3) {
            pick.output = still;
            for (auto *panel : pick.screens)
                if (panel->geometry().contains(QCursor::pos())) pick.output = panel->still;
            pick.loop.quit();
            return;
        }
        if (e->key() == Qt::Key_Space || e->key() == Qt::Key_1 || e->key() == Qt::Key_2) {
            const bool windows = e->key() == Qt::Key_Space ? !pick.windows : e->key() == Qt::Key_2;
            if (windows && pick.frames.isEmpty()) return;
            pick.windows = windows;
            for (auto *panel : pick.screens) {
                panel->setCursor(windows ? Qt::PointingHandCursor : Qt::CrossCursor);
                panel->current = QCursor::pos() - panel->geometry().topLeft();
                panel->update();
            }
        }
    }
    void closeEvent(QCloseEvent *) override { pick.loop.quit(); }
};

int desktopCapture(int mode) {
    auto *target = QGuiApplication::screenAt(QCursor::pos());
    if (!target) target = QGuiApplication::primaryScreen();
    if (!target) return host->fail("No display is available.");
    if (mode == Screen) return host->keep(grabScreen(target));
    Pick p;
    p.windows = mode == WindowMode;
    p.frames = windowRects();
    if (p.windows && p.frames.isEmpty()) return host->fail("No visible window found. Try area capture.");
    std::vector<std::unique_ptr<Selector>> selectors;
    Selector *active = nullptr;
    for (auto *screen : QGuiApplication::screens()) {
        auto image = grabScreen(screen);
        if (image.isNull()) continue;
        selectors.push_back(std::make_unique<Selector>(screen, std::move(image), p));
        if (screen == target) active = selectors.back().get();
    }
    if (selectors.empty()) return host->fail("Cannot read the screen. Check capture permissions.");
    if (!active) active = selectors.front().get();
    for (const auto &s : selectors) s->show();
    active->raise();
    // X11 keyboard grabs deliver Escape without disturbing the previous focus.
    if (qApp->platformName() != "xcb") active->activateWindow();
    active->grabKeyboard();
    QObject::connect(qApp, &QGuiApplication::screenRemoved, &p.loop, &QEventLoop::quit);
    p.loop.exec();
    active->releaseKeyboard();
    return p.output.isNull() ? 0 : host->keep(std::move(p.output));
}
}
#endif

int32_t ui_capture(int32_t mode, int32_t ms) {
    struct Resume {
        ~Resume() {
#ifdef BLOODSHOT_XCB_SHM
            // A completed or canceled area selection no longer needs the full screen.
            discardUnusedPixels();
#endif
            if (host->borrowed) {
                host->session.reset();
                host->borrowed = false;
            }
        }
    } resume;
    if (host->timings && mode == Screen && !ms) host->captureTime.start();
    const bool visible = host->win.isVisible() || host->borrowed ||
        (host->previews && host->previews->isVisible());
    ui_present(0);
    ui_hide();
    if (ms > 0) {
        QProgressDialog counter("Preparing capture…", "Cancel", 0, ms);
        counter.setWindowTitle("Bloodshot");
        counter.setWindowFlag(Qt::WindowStaysOnTopHint);
        counter.setAutoReset(false);
        counter.show();
        QEventLoop wait;
        QTimer timer;
        QElapsedTimer elapsed;
        elapsed.start();
        QObject::connect(&counter, &QProgressDialog::canceled, &wait, &QEventLoop::quit);
        QObject::connect(&timer, &QTimer::timeout, &wait, [&] {
            const int value = qMin(ms, int(elapsed.elapsed()));
            counter.setLabelText(QString("Capturing in %1 s").arg((ms-value+999)/1000));
            counter.setValue(value);
            if (value >= ms) wait.quit();
        });
        timer.start(50);
        wait.exec();
        if (counter.wasCanceled()) return 0;
    }
    if (visible || ms > 0 || host->tray) {
        QGuiApplication::sync();
        int delay = 60;
#ifdef Q_OS_LINUX
        if (!usesPortal() && QGuiApplication::platformName() == "xcb" && desktopSettled()) delay = 0;
#elif defined(Q_OS_WIN)
        // DwmFlush can return immediately on an uncomposited display.
        // Allow one refresh for uncovered windows to handle their paint events.
        QElapsedTimer wait;
        wait.start();
        if (desktopSettled()) delay = qMax(0,17-int(wait.elapsed()));
#endif
        if (delay) {
            QEventLoop settle;
            QTimer::singleShot(delay, Qt::PreciseTimer, &settle, &QEventLoop::quit);
            settle.exec();
        }
    }
#ifdef Q_OS_MACOS
    return macCapture(mode);
#else
#ifdef Q_OS_LINUX
    if (usesPortal()) return portalCapture(mode);
#endif
    return desktopCapture(mode);
#endif
}
#ifdef Q_OS_LINUX
#include "capture.moc"
#endif
