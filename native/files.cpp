#include "host.hpp"
#include <QtSvg/QSvgRenderer>
#include <QtCore/QBuffer>
#include <QtCore/QDir>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QTemporaryFile>
#include <QtCore/QDateTime>
#include <QtGui/QClipboard>
#include <QtGui/QImageReader>
#include <QtGui/QImageWriter>
#include <QtGui/QMouseEvent>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <QtCore/QFutureWatcher>

#ifdef BLOODSHOT_FAST_PNG
#include <optional>
std::optional<QString> fastPng(QIODevice &out, const QImage &img);
#endif

void useTheme(QApplication &app) {
    app.setFont(face(13, 450));
    app.setStyle("Fusion");
    QPalette p;
    p.setColor(QPalette::Window, QColor("#212226"));
    p.setColor(QPalette::WindowText, QColor("#f4f4f5"));
    p.setColor(QPalette::Base, QColor("#18191b"));
    p.setColor(QPalette::AlternateBase, QColor("#27282c"));
    p.setColor(QPalette::Text, QColor("#f4f4f5"));
    p.setColor(QPalette::Button, QColor("#34353b"));
    p.setColor(QPalette::ButtonText, QColor("#f4f4f5"));
    p.setColor(QPalette::ToolTipBase, QColor("#38393f"));
    p.setColor(QPalette::ToolTipText, QColor("#fafafa"));
    p.setColor(QPalette::Highlight, QColor("#c84326"));
    p.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(p);
    app.setStyleSheet(
        "QMenu {background:#28292d;color:#fafafa;padding:5px;border:1px solid #44454a;}"
        "QMenu::item {padding:7px 19px 7px 12px;border-radius:5px;}"
        "QMenu::item:selected {background:#43444b;}"
        "QMenu::separator {height:1px;background:#3e4045;margin:4px 6px;}"
        "QToolTip {color:#fff;background:#35363c;padding:5px;border:1px solid #52545a;}"
        "QLineEdit, QPlainTextEdit {border:1px solid #505157;border-radius:5px;padding:6px;}"
        "QPushButton {background:#3c3d42;padding:7px 16px;border-radius:5px;color:white;}"
        "QPushButton:default {background:#cf4425;}"
        "QPushButton:hover {background:#505156;}");
}

int Host::readImage(const QString &path) {
    if (path.isEmpty()) {
        const QImage image = app.clipboard()->image();
        if (image.isNull()) return fail("The clipboard does not contain an image.");
        buffer = "Clipboard";
        return keep(image);
    }
    if (path == ":/coast.svg") {
        buffer = "Sunset Coast";
        QSvgRenderer art(path);
        if (!art.isValid()) return fail("Cannot load the bundled image.");
        QImage image(art.defaultSize(), QImage::Format_RGB32);
        image.fill(Qt::black);
        QPainter p(&image);
        art.render(&p);
        p.end();
        return keep(std::move(image));
    }
    const QFileInfo file(path);
    if (!file.isFile() || file.size() > 256 * 1024 * 1024)
        return fail("Choose a local PNG, JPEG, BMP, or WebP file under 256 MB.");
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    const auto format = reader.format().toLower();
    if (format != "png" && format != "jpg" && format != "jpeg" && format != "webp" && format != "bmp")
        return fail("Choose a PNG, JPEG, BMP, or supported WebP image.");
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (!validSize(size.width(), size.height())) return fail("The image is invalid or exceeds the 64 MP size limit.");
    QImage img = reader.read();
    if (img.isNull()) return fail(reader.errorString());
    buffer = file.fileName();
    return keep(std::move(img));
}
int32_t ui_load(SlBytes path, size_t n) { return host->readImage(utf(path,n)); }

static QString outputFormat(const QString &file) {
    QString ext = QFileInfo(file).suffix().toLower();
    if (ext == "jpg") ext = "jpeg";
    if (ext == "png" || ext == "jpeg" || ext == "webp") return ext;
    return {};
}

static QString writeImage(const QImage &img, const QString &path, bool replace) {
    const auto fmt = outputFormat(path);
    if (fmt.isEmpty()) return "Use a .png, .jpg, or .webp file name.";
    auto encode = [&](QIODevice *device) -> QString {
#ifdef BLOODSHOT_FAST_PNG
        if (fmt == "png") {
            if (auto result = fastPng(*device,img)) return *result;
        }
#endif
        QImageWriter writer(device, fmt.toLatin1());
        if (fmt == "png") writer.setCompression(15);
        else writer.setQuality(94);
        if (fmt == "jpeg" && img.hasAlphaChannel()) {
            QImage flat(img.size(), QImage::Format_RGB32);
            flat.fill(Qt::white);
            QPainter p(&flat);
            p.drawImage(0, 0, img);
            p.end();
            if (!writer.write(flat)) return writer.errorString();
        } else if (!writer.write(img)) return writer.errorString();
        return {};
    };
    if (!replace) {
        // No-clobber for keyboard shortcuts and scripts. Publish only a complete file.
        QTemporaryFile tmp(QFileInfo(path).absolutePath() + "/.bloodshot-XXXXXX");
        if (!tmp.open()) return tmp.errorString();
        auto error = encode(&tmp);
        if (!error.isEmpty()) return error;
        if (!tmp.flush()) return tmp.errorString();
        tmp.close();
        if (!tmp.rename(path)) return "Cannot save the image. Choose a new file name.";
        tmp.setAutoRemove(false);
        return {};
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return file.errorString();
    const auto error = encode(&file);
    if (!error.isEmpty()) return error;
    return file.commit() ? QString() : file.errorString();
}

static QImage scaled(const QImage &source, QSize target) {
    if (source.size() == target) return source;
    return source.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

void Host::save(const QImage &image, const QString &path, int id, QSize size) {
    auto *watch = new QFutureWatcher<QString>(&win);
    QObject::connect(watch, &QFutureWatcher<QString>::finished, &win, [this, watch, id, path] {
        auto error = watch->result();
        win.post({error.isEmpty() ? Saved : Failure, id}, error.isEmpty() ? QFileInfo(path).fileName() : error);
        watch->deleteLater();
    });
    watch->setFuture(QtConcurrent::run(&jobs, [image, path, size] {
        const auto output = scaled(image,size);
        return output.isNull() ? QString("Cannot allocate the export image.") : writeImage(output, path, true);
    }));
}

int Host::recognize(const QImage &image) {
    if (ocr) return fail("Text recognition is already running.");
    auto exe = QStandardPaths::findExecutable("tesseract");
    const QDir bundled(QCoreApplication::applicationDirPath() + "/ocr");
    const bool useBundle = exe.isEmpty() && QFileInfo(bundled.filePath("tesseract")).isExecutable();
    if (useBundle) exe = bundled.filePath("tesseract");
    if (exe.isEmpty()) return fail("Install Tesseract to read text on this device.");
    auto *proc = new QProcess(&win);
    if (useBundle) {
        auto env = QProcessEnvironment::systemEnvironment();
        if (!env.contains("TESSDATA_PREFIX")) env.insert("TESSDATA_PREFIX", bundled.filePath("tessdata"));
        proc->setProcessEnvironment(env);
    }
    ocr = proc;
    auto *watch = new QFutureWatcher<QByteArray>(&win);
    auto finish = [this, proc](bool ok) {
        if (ocr != proc) return;
        ocr = nullptr;
        const auto text = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
        if (!ok) win.post({Failure}, "Tesseract could not read this image. Check the installed language data.");
        else if (text.isEmpty()) win.post({Failure}, "No text found. Try a tighter crop.");
        else if (text.toUtf8().size() > 65536) win.post({Failure}, "Too much text. Try a smaller crop.");
        else win.post({Recognized}, text);
        proc->deleteLater();
    };
    QObject::connect(proc, &QProcess::finished, &win, [finish](int code, QProcess::ExitStatus s) {
        finish(s == QProcess::NormalExit && code == 0);
    });
    QObject::connect(proc, &QProcess::errorOccurred, &win, [finish](auto) { finish(false); });
    QObject::connect(watch, &QFutureWatcher<QByteArray>::finished, &win, [proc, watch, exe, finish] {
        auto bytes = watch->result();
        watch->deleteLater();
        if (bytes.isEmpty()) { finish(false); return; }
        QObject::connect(proc, &QProcess::started, proc, [proc, bytes] {
            proc->write(bytes);
            proc->closeWriteChannel();
        });
        QStringList args = {"stdin", "stdout"};
        const auto lang = qEnvironmentVariable("BLOODSHOT_OCR_LANG");
        if (!lang.isEmpty()) args << "-l" << lang;
        proc->start(exe, args);
        QTimer::singleShot(60000, proc, [proc] { if (proc->state() != QProcess::NotRunning) proc->kill(); });
    });
    watch->setFuture(QtConcurrent::run(&jobs, [image] {
        QByteArray bytes;
        QBuffer buf(&bytes);
        buf.open(QIODevice::WriteOnly);
        if (!image.save(&buf, "PPM")) bytes.clear();
        return bytes;
    }));
    return 1;
}

class Pin final : public QWidget {
    QImage image;
    QPoint offset;
public:
    explicit Pin(const QImage &img) : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint), image(img) {
        setAttribute(Qt::WA_DeleteOnClose);
        setProperty("bloodshotPin", true);
        setWindowTitle("Bloodshot • Pinned");
        setToolTip("Drag to move  ·  Scroll to resize  ·  Right-click for options  ·  Esc to close");
        auto *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen) screen = QGuiApplication::primaryScreen();
        const auto available = screen->availableGeometry();
        resize(img.size().scaled(available.size() * 0.48, Qt::KeepAspectRatio).boundedTo(img.size()));
        move(available.topRight() - QPoint(width() + 24, -48));
        setCursor(Qt::OpenHandCursor);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(rect(), image);
        p.setPen(QColor(255,255,255,96));
        p.drawRect(rect().adjusted(0,0,-1,-1));
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::RightButton) {
            QMenu menu(this);
            auto *copy = menu.addAction("Copy image");
            auto *closePin = menu.addAction("Unpin");
            auto *choice = menu.exec(e->globalPosition().toPoint());
            if (choice == copy) QApplication::clipboard()->setImage(image);
            if (choice == closePin) close();
        } else {
            offset = e->globalPosition().toPoint() - pos();
            if (windowHandle()) windowHandle()->startSystemMove();
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (e->buttons().testFlag(Qt::LeftButton)) move(e->globalPosition().toPoint() - offset);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_Escape) close();
        if (e->matches(QKeySequence::Copy)) QApplication::clipboard()->setImage(image);
    }
    void mouseDoubleClickEvent(QMouseEvent *) override { close(); }
    void wheelEvent(QWheelEvent *e) override {
        auto target = size() * (e->angleDelta().y() > 0 ? 1.12 : 0.89);
        if (target.width() > 50 && target.height() > 24 && target.width() <= screen()->availableSize().width())
            resize(image.size().scaled(target, Qt::KeepAspectRatio));
    }
};

int32_t ui_output(int32_t id, int32_t mode, SlBytes path, size_t n, int32_t w, int32_t h) {
    if (!validSize(w,h)) return host->fail("The output exceeds the size limit. Use a smaller width.");
    const auto source = host->images.value(id);
    if (source.isNull()) return host->fail("No image to export.");
    if (mode == 4) {
        host->save(source, utf(path,n), id, QSize(w,h));
        return 1;
    }
    const auto image = scaled(source,QSize(w,h));
    if (image.isNull()) return host->fail("No image to export.");
    switch (mode) {
    case 1: QApplication::clipboard()->setImage(image); break;
    case 2: (new Pin(image))->show(); break;
    case 3: return host->recognize(image);
    case 5: {
        const QString error = writeImage(image, utf(path,n), false);
        if (!error.isEmpty()) return host->fail(error);
        break;
    }
    default: return host->fail("Unknown destination.");
    }
    return 1;
}

void ui_clipboard(SlBytes s, size_t n) { QApplication::clipboard()->setText(utf(s,n)); }

uint32_t ui_color(uint32_t rgb) {
    QColor c = QColorDialog::getColor(colorOf(rgb), &host->win, "Choose color");
    return c.isValid() ? c.rgb() : 0;
}

void ui_menu(SlBytes labels, size_t n, double x, double y, int32_t *selection) {
    QMenu menu(&host->win);
    int i = 0;
    for (const auto &label : utf(labels,n).split('\n')) {
        if (label.isEmpty()) menu.addSeparator();
        else menu.addAction(label)->setData(i++);
    }
    QAction *choice = menu.exec(host->win.mapToGlobal(QPoint(qRound(x),qRound(y))));
    *selection = choice ? choice->data().toInt() : -1;
}

int32_t ui_dialog(int32_t mode, SlBytes s, size_t n) {
    QWidget *parent = host->win.isVisible() ? &host->win : nullptr;
    const auto initial = utf(s, n);
    if (mode == 1) {
        host->buffer = QFileDialog::getOpenFileName(parent, "Open image", {},
            "Images (*.png *.jpg *.jpeg *.webp *.bmp);;All files (*)");
        return !host->buffer.isEmpty();
    }
    if (mode == 2) {
        auto directory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        if (!QDir(directory).exists()) directory = QDir::homePath();
        const auto name = QDateTime::currentDateTime().toString("'Bloodshot 'yyyy-MM-dd' at 'HH.mm.ss.zzz");
        QFileDialog dialog(parent, "Save image", directory);
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        QStringList formats = {"PNG image (*.png)", "JPEG image (*.jpg *.jpeg)"};
        if (QImageWriter::supportedImageFormats().contains("webp")) formats << "WebP image (*.webp)";
        dialog.setNameFilters(formats);
        dialog.setDefaultSuffix("png");
        dialog.selectFile(name);
        QObject::connect(&dialog, &QFileDialog::filterSelected, &dialog, [&](const QString &name) {
            dialog.setDefaultSuffix(name.startsWith("JPEG") ? "jpg" : name.startsWith("WebP") ? "webp" : "png");
        });
        if (!dialog.exec()) return 0;
        host->buffer = dialog.selectedFiles().value(0);
        return !host->buffer.isEmpty();
    }
    if (mode == 3) {
        bool ok = false;
        const auto text = QInputDialog::getText(parent, "Text annotation", "Text", QLineEdit::Normal,
                                               initial, &ok).trimmed();
        if (!ok || text.isEmpty()) return 0;
        if (text.toUtf8().size() > 2048) return host->fail("Use less than 2 KB of text.");
        host->buffer = text;
        return 1;
    }
    if (mode == 4) {
        QMessageBox box(QMessageBox::Warning, "Bloodshot", initial, QMessageBox::Discard | QMessageBox::Cancel, parent);
        box.setTextFormat(Qt::PlainText);
        box.setDefaultButton(QMessageBox::Cancel);
        return box.exec() == QMessageBox::Discard;
    }
    if (mode == 8) {
        bool ok = false;
        int n = QInputDialog::getInt(parent,"Join images","Rows to skip at the top of the second image",0,0,initial.toInt(),1,&ok);
        return ok ? n : -1;
    }
    if (mode == 7) {
        bool ok = false;
        int w = QInputDialog::getInt(parent,"Output size","Width in pixels",initial.toInt(),1,32767,1,&ok);
        return ok ? w : 0;
    }
    if (mode == 5 || mode == 6) {
        QDialog dialog(parent);
        dialog.setWindowTitle(mode == 5 ? "Recognized text" : "Keyboard shortcuts");
        QVBoxLayout layout(&dialog);
        QPlainTextEdit text(&dialog);
        text.setReadOnly(mode == 6);
        text.setPlainText(initial);
        layout.addWidget(&text);
        QDialogButtonBox buttons(QDialogButtonBox::Close, &dialog);
        if (mode == 5) {
            auto *copy = buttons.addButton("Copy text", QDialogButtonBox::AcceptRole);
            copy->setDefault(true);
            QObject::connect(copy, &QPushButton::clicked, &dialog, [&] {
                QApplication::clipboard()->setText(text.toPlainText());
                dialog.accept();
            });
        }
        QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout.addWidget(&buttons);
        dialog.resize(490, 476);
        return dialog.exec();
    }
    return 0;
}
