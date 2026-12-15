#ifndef QARCHIVER_CORE_ARCHIVEINFO_H
#define QARCHIVER_CORE_ARCHIVEINFO_H

// QArchiver / 小Q解压
// Read-only archive statistics and capability summary shared by the UI and
// tests.  All fields are derived from the listed entries and QFileInfo; the
// values are never persisted.
// 界面与测试共用只读压缩包统计与能力摘要。所有字段根据列表条目与 QFileInfo
// 计算，不会持久化。

#include <QDateTime>
#include <QList>
#include <QString>

#include "common/ArchiveConstants.h"
#include "common/ArchiveEntry.h"

class ArchiveBackend;

struct ArchiveStats {
    QString archivePath;
    ArchiveFormat format = ArchiveFormat::Unknown;
    qint64 archiveSize = 0;          // physical file size / 磁盘文件大小
    QDateTime modified;              // archive file mtime / 压缩包文件修改时间
    int fileCount = 0;
    int folderCount = 0;
    qint64 unpackedSize = 0;
    qint64 packedSize = 0;
    bool hasPackedSize = false;
    double ratio = -1.0;             // percentage saved, -1 = unknown
    bool encrypted = false;
    QString nameEncoding;
    bool readOnly = false;
    bool canModify = false;
    bool supportsEncryption = false;
    bool supportsVolume = false;
    QString backendName;
};

namespace ArchiveInfo {

// Collect archive statistics from an already listed entry set.  The backend may
// be null (e.g. in unit tests); capabilities then follow the read-only policy
// of the format itself.
// 从已列出的条目集合汇总压缩包统计。后端可以为空（例如单元测试）；
// 此时能力按格式自身的只读策略计算。
ArchiveStats collect(const QString &archivePath,
                     ArchiveFormat format,
                     const QList<ArchiveEntry> &entries,
                     const QString &nameEncoding,
                     ArchiveBackend *backend);

// Human-readable capability flags for the properties dialog.
// 供属性对话框使用的可读能力说明。
QString capabilitiesText(const ArchiveStats &stats);

} // namespace ArchiveInfo

#endif // QARCHIVER_CORE_ARCHIVEINFO_H
