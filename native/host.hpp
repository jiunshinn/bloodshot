#pragma once

#include "api.h"
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QSystemTrayIcon>
#include <QtWidgets/QMenu>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtCore/QTimer>
#include <QtCore/QElapsedTimer>
#include <QtCore/QQueue>
#include <QtCore/QHash>
#include <QtCore/QCache>
#include <QtCore/QPointer>
#include <QtCore/QThreadPool>
#include <QtCore/QProcess>
#include <QtCore/QFileInfo>
#include <QtCore/QEventLoop>
#include <memory>

// Same values as events.blood. Qt posts platform messages to one owner thread.
enum SlKind { Resize = 1, Motion, Press, Release, Key, Wheel, Close, Wake,
              FileDrop, DoublePress, Saved, Failure, Recognized, Leave, Activated, TrayAction,
              QuitRequest, SessionEnded, PreviewAction, CaptureRequest };
struct Notice {
    SlEvent event;
    QString text;
};

class CanvasWindow final : public QWidget {
public:
    QImage surface, backing;
    QQueue<Notice> pending;
    QEventLoop *waiting = nullptr;
    QTimer wake, tip;
    QString hint;
    CanvasWindow();
    void post(SlEvent event, const QString &text = {});
    bool event(QEvent *e) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void showImage(int w, int h);
};

class DesktopApplication final : public QApplication {
public:
    using QApplication::QApplication;
    bool event(QEvent *) override;
};

struct Host {
    int argc = 1;
    char appName[16] = "bloodshot";
    char *argv[2] = {appName, nullptr};
    DesktopApplication app{argc, argv};
    CanvasWindow win;
    std::unique_ptr<QWidget> previews;
    std::unique_ptr<QObject> session;
#ifdef BLOODSHOT_XCB_SHM
    std::unique_ptr<QObject> x11;
#endif
    int corner = 0;
    int suspended = 0;
    bool present = false;
    bool borrowed = false;
    std::unique_ptr<QMenu> trayMenu;
    std::unique_ptr<QSystemTrayIcon> tray;
    QHash<int, QImage> images;
    struct Protected {
        QList<QRect> boxes;
        QRgb color;
        QImage image;
    };
    QCache<int, Protected> protectedImages{64000000};
    int counter = 0;
    QString buffer, font;
    QImage output;
    std::unique_ptr<QPainter> painter;
    QHash<QString, QPixmap> icons;
    QThreadPool jobs;
    QPointer<QProcess> ocr;
    bool paintingOutput = false;
    bool failedDraw = false;
    const bool timings = qEnvironmentVariableIntValue("BLOODSHOT_TIMINGS") == 1;
    QElapsedTimer renderTime, captureTime;
    explicit Host(bool batch);
    ~Host();
    int keep(QImage image);
    int fail(const QString &reason);
    int readImage(const QString &path);
    void save(const QImage &image, const QString &path, int id, QSize size);
    int recognize(const QImage &image);
};

extern Host *host;
inline QString utf(SlBytes s, size_t n) { return QString::fromUtf8(s, qsizetype(n)); }
inline QRectF qr(const SlRect *r) { return {r->x, r->y, r->w, r->h}; }
inline QColor colorOf(uint32_t c) { return QColor::fromRgba(c); }
inline bool validSize(qint64 w, qint64 h) {
    return w > 0 && h > 0 && w <= 32767 && h <= 32767 && w * h <= 64000000;
}
QFont face(double px, int weight);
void useTheme(QApplication &app);
void drawIcon(QPainter &p, QRectF area, const QString &name, QRgb color);
void refreshPreviews();
#ifdef BLOODSHOT_XCB_SHM
void discardUnusedPixels();
#endif
