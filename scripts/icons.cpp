// Convert the app's SVG to the PNG-backed icon containers used by Windows and macOS.
// Run the optional "icons" build target only after changing assets/logo.svg.
#include <QtCore/QBuffer>
#include <QtCore/QDataStream>
#include <QtCore/QSaveFile>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

static void save(const QString &path, const QByteArray &bytes) {
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
        qFatal("Cannot write %s", qPrintable(path));
}
int main() {
    QSvgRenderer svg(QStringLiteral("assets/logo.svg"));
    if (!svg.isValid()) qFatal("Run this tool from the Bloodshot source directory");
    auto png = [&](int n, int inset = 0) {
        QImage image(n,n,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        svg.render(&p, QRectF(inset,inset,n-2*inset,n-2*inset));
        p.end();
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        if (!image.save(&buf, "PNG")) qFatal("PNG encoding failed");
        return buf.data();
    };

    const int sizes[] = {16,24,32,48,64,128,256};
    const quint16 count = sizeof(sizes) / sizeof(int);
    QByteArray ico, data;
    QDataStream index(&ico, QIODevice::WriteOnly);
    index.setByteOrder(QDataStream::LittleEndian);
    index << quint16(0) << quint16(1) << count;
    for (int n : sizes) {
        const auto bytes = png(n);
        index << quint8(n) << quint8(n) << quint8(0) << quint8(0)
              << quint16(1) << quint16(32) << quint32(bytes.size()) << quint32(6+count*16+data.size());
        data += bytes;
    }
    save("assets/logo.ico", ico + data);

    QByteArray body;
    QDataStream stream(&body,QIODevice::WriteOnly);
    for (auto entry : {std::pair{"icp4",16}, {"icp5",32}, {"icp6",64}, {"ic07",128},
                       {"ic08",256}, {"ic09",512}, {"ic10",1024}, {"ic11",32},
                       {"ic12",64}, {"ic13",256}, {"ic14",512}}) {
        const auto bytes = png(entry.second,entry.second/10);
        stream.writeRawData(entry.first,4);
        stream << quint32(bytes.size()+8);
        stream.writeRawData(bytes.constData(), bytes.size());
    }
    QByteArray icns;
    QDataStream header(&icns,QIODevice::WriteOnly);
    header.writeRawData("icns",4);
    header << quint32(body.size()+8);
    save("assets/logo.icns",icns + body);
}
