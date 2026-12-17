#ifndef ZSTDCODEC_H
#define ZSTDCODEC_H

// QArchiver / 小Q解压
// In-process Zstandard stream compression, decompression and verification.
// 进程内 Zstandard 流压缩、解压与完整性校验。

#include <QString>
#include <QtGlobal>

#include <functional>

namespace ZstdCodec {

enum class Result {
    Ok,
    Cancelled,
    Error
};

// Map QArchiver's preset compression levels to zstd levels (plan A):
// 1 -> 1, 3 -> 3, 6 -> 6, 7 -> 12, 9 -> 19.
// 将 QArchiver 预设级别映射为 zstd 级别（方案 A）。
int mapCompressionLevel(int presetLevel);

// Return the frame content size when encoded in the zstd frame header, or -1
// when unknown/not readable.  Used by the stream list view without invoking
// 7-Zip or libarchive.
// 返回 zstd 帧头中的原始大小；未知或不可读时返回 -1。
qint64 frameContentSize(const QString &path);

using CancelFn = std::function<bool()>;
// Progress callback receives (processed compressed/input bytes, total bytes or -1).
// 进度回调参数为（已处理字节数，总字节数或 -1）。
using ProgressFn = std::function<void(qint64, qint64)>;

Result compressFile(const QString &sourcePath,
                    const QString &destPath,
                    int presetLevel,
                    const CancelFn &isCancelled,
                    const ProgressFn &progress,
                    QString *errorMessage);

Result decompressFile(const QString &sourcePath,
                      const QString &destPath,
                      const CancelFn &isCancelled,
                      const ProgressFn &progress,
                      QString *errorMessage,
                      qint64 *writtenSize = nullptr);

Result verifyFile(const QString &sourcePath,
                  const CancelFn &isCancelled,
                  const ProgressFn &progress,
                  QString *errorMessage);

} // namespace ZstdCodec

#endif // ZSTDCODEC_H
