// QArchiver / 小Q解压
// In-process Zstandard stream compression, decompression and verification.
// 进程内 Zstandard 流压缩、解压与完整性校验。

#include "backends/zstd/ZstdCodec.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>

#include <limits>

#include <zstd.h>

namespace {

constexpr qint64 kBufferSize = 256 * 1024;

QString trCodec(const char *text)
{
    return QCoreApplication::translate("ZstdCodec", text);
}

QString zstdErrorString(size_t code)
{
    return QString::fromLatin1(ZSTD_getErrorName(code));
}

QString openError(const QString &path)
{
    return trCodec("Cannot open file: %1").arg(path);
}

bool writeAll(QFile *file, const char *data, size_t size, QString *errorMessage)
{
    if (size == 0) {
        return true;
    }
    const qint64 written = file->write(data, static_cast<qint64>(size));
    if (written != static_cast<qint64>(size)) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to write output file: %1")
                .arg(file->fileName());
        }
        return false;
    }
    return true;
}

ZstdCodec::Result decompressInternal(const QString &sourcePath,
                                     QFile *output,
                                     const ZstdCodec::CancelFn &isCancelled,
                                     const ZstdCodec::ProgressFn &progress,
                                     QString *errorMessage,
                                     qint64 *writtenSize)
{
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
        if (errorMessage) {
            *errorMessage = openError(sourcePath);
        }
        return ZstdCodec::Result::Error;
    }

    const qint64 sourceSize = source.size();
    ZSTD_DStream *dstream = ZSTD_createDStream();
    if (!dstream) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to allocate zstd decoder");
        }
        return ZstdCodec::Result::Error;
    }

    QByteArray input(kBufferSize, Qt::Uninitialized);
    QByteArray outputBuffer(kBufferSize, Qt::Uninitialized);
    qint64 totalRead = 0;
    qint64 totalWritten = 0;
    bool sawFrame = false;
    bool frameComplete = false;
    size_t lastRet = 1;

    auto cleanup = [dstream]() { ZSTD_freeDStream(dstream); };

    size_t initRet = ZSTD_initDStream(dstream);
    if (ZSTD_isError(initRet)) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to initialize zstd decoder: %1")
                .arg(zstdErrorString(initRet));
        }
        cleanup();
        return ZstdCodec::Result::Error;
    }

    for (;;) {
        if (isCancelled && isCancelled()) {
            cleanup();
            return ZstdCodec::Result::Cancelled;
        }

        const qint64 read = source.read(input.data(), input.size());
        if (read < 0) {
            if (errorMessage) {
                *errorMessage = trCodec("Failed to read input file: %1")
                    .arg(sourcePath);
            }
            cleanup();
            return ZstdCodec::Result::Error;
        }
        if (read == 0) {
            break;
        }
        totalRead += read;

        ZSTD_inBuffer zin{input.constData(), static_cast<size_t>(read), 0};
        while (zin.pos < zin.size) {
            if (isCancelled && isCancelled()) {
                cleanup();
                return ZstdCodec::Result::Cancelled;
            }
            if (frameComplete) {
                const size_t resetRet = ZSTD_initDStream(dstream);
                if (ZSTD_isError(resetRet)) {
                    if (errorMessage) {
                        *errorMessage = trCodec("Failed to reset zstd decoder: %1")
                            .arg(zstdErrorString(resetRet));
                    }
                    cleanup();
                    return ZstdCodec::Result::Error;
                }
                frameComplete = false;
            }

            ZSTD_outBuffer zout{outputBuffer.data(), outputBuffer.size(), 0};
            const size_t ret = ZSTD_decompressStream(dstream, &zout, &zin);
            if (ZSTD_isError(ret)) {
                if (errorMessage) {
                    *errorMessage = trCodec("Decompression failed (corrupted stream): %1")
                        .arg(zstdErrorString(ret));
                }
                cleanup();
                return ZstdCodec::Result::Error;
            }
            sawFrame = true;
            lastRet = ret;
            if (zout.pos > 0) {
                if (output
                    && !writeAll(output, outputBuffer.constData(), zout.pos, errorMessage)) {
                    cleanup();
                    return ZstdCodec::Result::Error;
                }
                totalWritten += static_cast<qint64>(zout.pos);
            }
            if (progress) {
                progress(totalRead, sourceSize);
            }
            if (ret == 0) {
                frameComplete = true;
            }
        }
    }

    cleanup();
    if (!sawFrame || !frameComplete || lastRet != 0) {
        if (errorMessage) {
            *errorMessage = trCodec("Decompression failed (truncated or invalid zstd stream)");
        }
        return ZstdCodec::Result::Error;
    }
    if (writtenSize) {
        *writtenSize = totalWritten;
    }
    if (progress) {
        progress(totalRead, sourceSize);
    }
    return ZstdCodec::Result::Ok;
}

} // namespace

namespace ZstdCodec {

int mapCompressionLevel(int presetLevel)
{
    switch (presetLevel) {
    case 1: return 1;
    case 3: return 3;
    case 6: return 6;
    case 7: return 12;
    case 9: return 19;
    default:
        if (presetLevel <= 1) {
            return 1;
        }
        if (presetLevel <= 3) {
            return 3;
        }
        if (presetLevel <= 6) {
            return 6;
        }
        if (presetLevel <= 7) {
            return 12;
        }
        return 19;
    }
}

qint64 frameContentSize(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return -1;
    }
    // A zstd frame header is at most 18 bytes; read a larger first block so
    // skipped frames / small inputs are still covered.
    const QByteArray head = file.read(64 * 1024);
    if (head.isEmpty()) {
        return -1;
    }
    const unsigned long long size = ZSTD_getFrameContentSize(
        head.constData(), static_cast<size_t>(head.size()));
    if (size == ZSTD_CONTENTSIZE_ERROR || size == ZSTD_CONTENTSIZE_UNKNOWN) {
        return -1;
    }
    if (size > static_cast<unsigned long long>(
            std::numeric_limits<qint64>::max())) {
        return -1;
    }
    return static_cast<qint64>(size);
}

Result compressFile(const QString &sourcePath,
                    const QString &destPath,
                    int presetLevel,
                    const CancelFn &isCancelled,
                    const ProgressFn &progress,
                    QString *errorMessage)
{
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
        if (errorMessage) {
            *errorMessage = openError(sourcePath);
        }
        return Result::Error;
    }
    const qint64 sourceSize = source.size();

    QFile dest(destPath);
    if (!dest.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage) {
            *errorMessage = openError(destPath);
        }
        return Result::Error;
    }

    ZSTD_CCtx *cctx = ZSTD_createCCtx();
    if (!cctx) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to allocate zstd encoder");
        }
        return Result::Error;
    }

    auto cleanup = [cctx]() { ZSTD_freeCCtx(cctx); };

    size_t ret = ZSTD_CCtx_setParameter(
        cctx, ZSTD_c_compressionLevel, mapCompressionLevel(presetLevel));
    if (ZSTD_isError(ret)) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to configure zstd encoder: %1")
                .arg(zstdErrorString(ret));
        }
        cleanup();
        return Result::Error;
    }
    if (sourceSize >= 0) {
        ret = ZSTD_CCtx_setPledgedSrcSize(
            cctx, static_cast<unsigned long long>(sourceSize));
        if (ZSTD_isError(ret)) {
            if (errorMessage) {
                *errorMessage = trCodec("Failed to configure zstd encoder: %1")
                    .arg(zstdErrorString(ret));
            }
            cleanup();
            return Result::Error;
        }
    }

    QByteArray input(kBufferSize, Qt::Uninitialized);
    QByteArray output(kBufferSize, Qt::Uninitialized);
    qint64 totalRead = 0;
    bool eof = false;
    ZSTD_inBuffer zin{nullptr, 0, 0};

    for (;;) {
        if (isCancelled && isCancelled()) {
            cleanup();
            return Result::Cancelled;
        }

        if (!eof && zin.pos == zin.size) {
            const qint64 read = source.read(input.data(), input.size());
            if (read < 0) {
                if (errorMessage) {
                    *errorMessage = trCodec("Failed to read input file: %1")
                        .arg(sourcePath);
                }
                cleanup();
                return Result::Error;
            }
            if (read == 0) {
                eof = true;
                zin = ZSTD_inBuffer{nullptr, 0, 0};
            } else {
                totalRead += read;
                zin = ZSTD_inBuffer{input.constData(),
                                    static_cast<size_t>(read), 0};
            }
        }

        ZSTD_outBuffer zout{output.data(), output.size(), 0};
        ret = ZSTD_compressStream2(
            cctx, &zout, &zin, eof ? ZSTD_e_end : ZSTD_e_continue);
        if (ZSTD_isError(ret)) {
            if (errorMessage) {
                *errorMessage = trCodec("Compression failed: %1")
                    .arg(zstdErrorString(ret));
            }
            cleanup();
            return Result::Error;
        }
        if (!writeAll(&dest, output.constData(), zout.pos, errorMessage)) {
            cleanup();
            return Result::Error;
        }
        if (progress) {
            progress(totalRead, sourceSize);
        }
        if (eof && ret == 0) {
            break;
        }
    }

    cleanup();
    if (!dest.flush()) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to flush output file: %1")
                .arg(destPath);
        }
        return Result::Error;
    }
    dest.close();
    if (sourceSize >= 0 && totalRead != sourceSize) {
        if (errorMessage) {
            *errorMessage = trCodec("Input file changed while compressing: %1")
                .arg(sourcePath);
        }
        return Result::Error;
    }
    return Result::Ok;
}

Result decompressFile(const QString &sourcePath,
                      const QString &destPath,
                      const CancelFn &isCancelled,
                      const ProgressFn &progress,
                      QString *errorMessage,
                      qint64 *writtenSize)
{
    QFile dest(destPath);
    if (!dest.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage) {
            *errorMessage = openError(destPath);
        }
        return Result::Error;
    }
    const Result result = decompressInternal(
        sourcePath, &dest, isCancelled, progress, errorMessage, writtenSize);
    if (result != Result::Ok) {
        return result;
    }
    if (!dest.flush()) {
        if (errorMessage) {
            *errorMessage = trCodec("Failed to flush output file: %1")
                .arg(destPath);
        }
        return Result::Error;
    }
    dest.close();
    return Result::Ok;
}

Result verifyFile(const QString &sourcePath,
                  const CancelFn &isCancelled,
                  const ProgressFn &progress,
                  QString *errorMessage)
{
    return decompressInternal(
        sourcePath, nullptr, isCancelled, progress, errorMessage, nullptr);
}

} // namespace ZstdCodec
