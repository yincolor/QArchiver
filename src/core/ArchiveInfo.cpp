// QArchiver / 小Q解压
// Archive statistics/capability calculation.
// 压缩包统计与能力计算。

#include "core/ArchiveInfo.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QStringList>
#include <limits>

#include "backends/ArchiveBackend.h"

namespace {

bool addChecked(qint64 &total, qint64 value)
{
    if (value <= 0) {
        return true;
    }
    if (total > std::numeric_limits<qint64>::max() - value) {
        return false;
    }
    total += value;
    return true;
}

} // namespace

namespace ArchiveInfo {

ArchiveStats collect(const QString &archivePath,
                     ArchiveFormat format,
                     const QList<ArchiveEntry> &entries,
                     const QString &nameEncoding,
                     ArchiveBackend *backend)
{
    ArchiveStats stats;
    stats.archivePath = archivePath;
    stats.format = format;
    stats.nameEncoding = nameEncoding.isEmpty()
        ? QStringLiteral("UTF-8") : nameEncoding;

    const QFileInfo info(archivePath);
    if (info.exists()) {
        stats.archiveSize = info.size();
        stats.modified = info.lastModified();
    }

    int files = 0;
    int folders = 0;
    qint64 unpacked = 0;
    qint64 packed = 0;
    bool hasPacked = false;
    for (const ArchiveEntry &entry : entries) {
        if (entry.isDir) {
            ++folders;
            continue;
        }
        ++files;
        addChecked(unpacked, entry.size);
        if (entry.packedSize > 0) {
            hasPacked = true;
            addChecked(packed, entry.packedSize);
        }
        if (entry.isEncrypted) {
            stats.encrypted = true;
        }
    }
    stats.fileCount = files;
    stats.folderCount = folders;
    stats.unpackedSize = unpacked;
    stats.packedSize = packed;
    stats.hasPackedSize = hasPacked;
    if (hasPacked && packed > 0 && unpacked > 0) {
        stats.ratio = (1.0 - static_cast<double>(packed)
                                / static_cast<double>(unpacked))
            * 100.0;
    }
    stats.readOnly = isReadOnlyFormat(format);
    if (backend) {
        stats.readOnly = backend->isReadOnly();
        stats.canModify = !stats.readOnly && backend->supportsAppend();
        stats.supportsEncryption = backend->supportsEncryption();
        stats.supportsVolume = backend->supportsVolume();
        stats.backendName = QString::fromLatin1(backend->metaObject()->className());
    }
    return stats;
}

QString capabilitiesText(const ArchiveStats &stats)
{
    QStringList values;
    values << (stats.readOnly
        ? QCoreApplication::translate("ArchiveInfo", "read-only")
        : QCoreApplication::translate("ArchiveInfo", "read/write"));
    if (stats.canModify) {
        values << QCoreApplication::translate("ArchiveInfo", "add/delete");
    }
    if (stats.supportsEncryption) {
        values << QCoreApplication::translate("ArchiveInfo", "encryption");
    }
    if (stats.supportsVolume) {
        values << QCoreApplication::translate("ArchiveInfo", "split volumes");
    }
    return values.join(QStringLiteral(", "));
}

} // namespace ArchiveInfo
