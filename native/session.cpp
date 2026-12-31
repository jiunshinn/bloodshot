// Each login session owns one stack. Shortcuts send only a capture command.
// No image data, file names or executable commands cross this local socket.
#include "host.hpp"
#include <QtCore/QDir>
#include <QtCore/QLockFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QThread>
#include <QtWidgets/QToolTip>
#include <QtNetwork/QLocalServer>
#include <QtNetwork/QLocalSocket>

namespace {
constexpr int Pause = 5;
constexpr int Deadline = 1500;

class Session final : public QObject {
public:
    explicit Session(const QString &path) : lock(path) {
        server.setSocketOptions(QLocalServer::UserAccessOption);
        connect(&server,&QLocalServer::newConnection,this,[this] {
            while (auto *peer = server.nextPendingConnection()) {
                peer->setReadBufferSize(8);
                connect(peer,&QLocalSocket::disconnected,peer,&QObject::deleteLater);
                connect(peer,&QLocalSocket::readyRead,this,[this,peer] { receive(peer); });
                QTimer::singleShot(Deadline,peer,[peer] {
                    if (!peer->property("handled").toBool()) peer->abort();
                });
                if (peer->bytesAvailable()) receive(peer);
            }
        });
    }

    // A batch capture keeps the connection open until the desktop is clear.
    // If the caller exits early the OS closes the socket and we restore the stack.
    void receive(QLocalSocket *peer) {
        if (peer->property("handled").toBool() || peer->bytesAvailable() < 8) return;
        peer->setProperty("handled",true);
        const auto msg = peer->read(8);
        const int kind = quint8(msg[4]), delay = quint8(msg[5]);
        const int corner = quint8(msg[6]), flags = quint8(msg[7]);
        if (msg.left(4) != "SL02" || kind > Pause || delay > 30 || corner > 4 || flags > 3) {
            peer->abort();
            return;
        }
        if (kind == Pause) {
            if (host->suspended++ == 0) {
                restoreDrawing = host->win.isVisible();
                if (restoreDrawing) {
                    host->win.tip.stop();
                    host->win.hide();
                    QToolTip::hideText();
                }
            }
            connect(peer,&QLocalSocket::disconnected,this,[this] {
                if (--host->suspended != 0) return;
                if (restoreDrawing && !host->present) host->win.show();
                refreshPreviews();
            });
            refreshPreviews();
            QGuiApplication::sync();
        } else {
            host->win.post({CaptureRequest,kind,flags,delay,double(corner)});
        }
        peer->write("1",1);
        peer->flush();
        if (kind != Pause) peer->disconnectFromServer();
    }

    bool restoreDrawing = false;
    QLockFile lock;
    QLocalServer server;
    QLocalSocket client;
};

struct Address {
    QString lock, socket;
};
Address address() {
#ifdef Q_OS_LINUX
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
#else
    // QStandardPaths::RuntimeLocation points at the home directory on Windows.
    const QString dir = QDir::tempPath();
#endif
    if (dir.isEmpty()) return {};
    const QString login = QDir::homePath() + "/" + qEnvironmentVariable("WAYLAND_DISPLAY")
        + "/" + qEnvironmentVariable("DISPLAY") + "/" + qEnvironmentVariable("SESSIONNAME");
    const QString base = "bloodshot-02-" + QString::number(qHash(login,0),16);
    const QString path = QDir(dir).filePath(base);
#ifdef Q_OS_WIN
    return {path + ".lock",base};
#else
    return {path + ".lock",path};
#endif
}

// Return zero if no server has started. Retry only a failed connection, never
// a request for which the server might already have started a capture.
int sendRequest(QLocalSocket &peer, const QString &name, int kind, int delay, int corner, int flags) {
    peer.connectToServer(name);
    if (!peer.waitForConnected(200)) { peer.abort(); return 0; }
    QByteArray msg("SL02");
    msg.append(char(kind == -2 ? Pause : kind));
    msg.append(char(delay));
    msg.append(char(corner));
    msg.append(char(flags));
    peer.write(msg);
    peer.flush();
    if ((!peer.bytesAvailable() && !peer.waitForReadyRead(Deadline)) || peer.read(1) != "1") return -1;
    return 1;
}
}

int32_t ui_forward(int32_t kind, int32_t delay, int32_t corner, int32_t flags) {
    const auto addr = address();
    if (addr.lock.isEmpty() || !QFileInfo::exists(addr.lock)) return 0;
    int argc = 1;
    char name[] = "bloodshot";
    char *argv[] = {name,nullptr};
    QCoreApplication app(argc,argv);
    QLocalSocket peer;
    return sendRequest(peer,addr.socket,kind,delay,corner,flags);
}

int32_t ui_attach(int32_t kind, int32_t delay, int32_t corner, int32_t flags) {
    host->corner = corner;
    if (kind == -1) return 0;
    const auto addr = address();
    if (addr.lock.isEmpty()) return 0;
    auto session = std::make_unique<Session>(addr.lock);
    if (session->lock.tryLock()) {
        if (kind == -2) return 0;
        QLocalServer::removeServer(addr.socket);
        if (!session->server.listen(addr.socket)) return host->fail(session->server.errorString());
        host->session = std::move(session);
        return 0;
    }
    // An imported file can start a stack. Never send its path to another app.
    if (kind == -3 || session->lock.error() != QLockFile::LockFailedError) return 0;
    // Another process may have obtained the lock just before listen().
    for (int i = 0; i < 4; ++i) {
        int result = sendRequest(session->client,addr.socket,kind,delay,corner,flags);
        if (result < 0) return host->fail("The running capture is busy. Try again.");
        if (result > 0) {
            if (kind != -2) return 1;
            host->borrowed = true;
            host->session = std::move(session);
            return 0;
        }
        QThread::msleep(10);
    }
    return host->fail("Cannot reach the existing preview stack. Try again.");
}
