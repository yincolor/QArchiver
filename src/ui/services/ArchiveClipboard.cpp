// QArchiver / 小Q解压
// Clipboard serialization for cross-archive copying.
// 跨压缩包复制的剪贴板序列化。

#include "ui/services/ArchiveClipboard.h"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>

#include "utils/FileUtils.h"

bool ArchiveClipboardPayload::isValid() const
{
    if (stagingRoot.isEmpty() || relativePaths.isEmpty()) {
        return false;
    }
    if (!QFileInfo(stagingRoot).isDir()) {
        return false;
    }
    for (const QString &path : relativePaths) {
        const QString normalized = FileUtils::normalizeEntryPath(path);
        if (normalized.isEmpty()) {
            continue;
        }
        const QString candidate = QDir(stagingRoot).filePath(normalized);
        if (QFileInfo::exists(candidate) || QFileInfo(candidate).isSymLink()) {
            return true;
        }
    }
    return false;
}

namespace ArchiveClipboard {

QString mimeType()
{
    return QStringLiteral("application/x-qarchiver-archive-entries");
}

void set(const QString &stagingRoot, const QStringList &relativePaths)
{
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return;
    }
    QJsonObject object;
    object.insert(QStringLiteral("stagingRoot"), stagingRoot);
    object.insert(QStringLiteral("paths"),
                  QJsonArray::fromStringList(relativePaths));
    auto *mime = new QMimeData;
    mime->setData(mimeType(),
                  QJsonDocument(object).toJson(QJsonDocument::Compact));
    clipboard->setMimeData(mime);
}

ArchiveClipboardPayload get()
{
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return {};
    }
    const QMimeData *mime = clipboard->mimeData();
    if (!mime || !mime->hasFormat(mimeType())) {
        return {};
    }
    const QJsonDocument document =
        QJsonDocument::fromJson(mime->data(mimeType()));
    if (!document.isObject()) {
        return {};
    }
    const QJsonObject object = document.object();
    ArchiveClipboardPayload payload;
    payload.stagingRoot = object.value(QStringLiteral("stagingRoot")).toString();
    const QJsonArray paths = object.value(QStringLiteral("paths")).toArray();
    for (const QJsonValue &value : paths) {
        const QString path = FileUtils::normalizeEntryPath(value.toString());
        if (!path.isEmpty()) {
            payload.relativePaths << path;
        }
    }
    return payload;
}

bool hasValidPayload()
{
    return get().isValid();
}

} // namespace ArchiveClipboard
