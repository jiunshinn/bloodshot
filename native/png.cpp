// Fast, lossless path for typical desktop captures. Qt handles large images,
// other file formats and systems without libdeflate.
#include <QtCore/QIODevice>
#include <QtCore/QtEndian>
#include <QtGui/QImage>
#include <libdeflate.h>
#include <cstring>
#include <memory>
#include <new>
#include <optional>

namespace {
bool u32(QIODevice &out, quint32 value) {
    const auto word = qToBigEndian(value);
    return out.write(reinterpret_cast<const char *>(&word), 4) == 4;
}
bool chunk(QIODevice &out, const char name[5], const char *data, quint32 length) {
    auto crc = libdeflate_crc32(0, name, 4);
    if (length) crc = libdeflate_crc32(crc, data, length);
    return u32(out, length) && out.write(name, 4) == 4 &&
           (!length || out.write(data, length) == length) && u32(out, crc);
}
}

// An empty optional means no bytes were written and the caller can use Qt.
std::optional<QString> fastPng(QIODevice &out, const QImage &img) {
    const auto w = img.width(), h = img.height();
    if (img.isNull() || qint64(w)*h > 16000000) return {};
    std::unique_ptr<libdeflate_compressor, decltype(&libdeflate_free_compressor)>
        compressor(libdeflate_alloc_compressor(1), libdeflate_free_compressor);
    if (!compressor) return {};
    const size_t row = 4 * size_t(w) + 1;
    const size_t length = row * h;
    std::unique_ptr<char[]> input(new (std::nothrow) char[length]);
    if (!input) return {};
    {
        // Qt converts channel order and removes alpha premultiplication.
        const auto src = img.convertToFormat(QImage::Format_RGBA8888);
        if (src.isNull()) return {};
        for (int y=0; y<h; ++y) {
            auto *line = input.get() + y * row;
            *line = 0; // PNG filter None
            std::memcpy(line+1, src.constScanLine(y), row-1);
        }
    }
    const auto limit = libdeflate_zlib_compress_bound(compressor.get(),length);
    std::unique_ptr<char[]> bytes(new (std::nothrow) char[limit]);
    if (!bytes) return {};
    const auto size = libdeflate_zlib_compress(compressor.get(),input.get(),length,bytes.get(),limit);
    if (!size) return {};
    char header[13]{};
    qToBigEndian<quint32>(w,header);
    qToBigEndian<quint32>(h,header+4);
    header[8] = 8;
    header[9] = 6; // 8-bit RGBA, no interlace
    if (out.write("\x89PNG\r\n\x1a\n",8) != 8 ||
        !chunk(out,"IHDR",header,sizeof header) || !chunk(out,"IDAT",bytes.get(),quint32(size)) ||
        !chunk(out,"IEND",nullptr,0)) return out.errorString();
    return QString{};
}
