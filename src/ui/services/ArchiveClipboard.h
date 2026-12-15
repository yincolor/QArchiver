#ifndef QARCHIVER_UI_SERVICES_ARCHIVECLIPBOARD_H
#define QARCHIVER_UI_SERVICES_ARCHIVECLIPBOARD_H

// QArchiver / 小Q解压
// Cross-archive copy/paste payload stored in the system clipboard.
// 存放在系统剪贴板中的跨压缩包复制/粘贴载荷。

#include <QString>
#include <QStringList>

struct ArchiveClipboardPayload {
    QString stagingRoot;
    QStringList relativePaths;

    bool isValid() const;
};

namespace ArchiveClipboard {

// Custom clipboard MIME type.  The staged files live on disk so another
// QArchiver process can paste them as well.
// 自定义剪贴板 MIME 类型。暂存文件位于磁盘，因此其他 QArchiver 进程也能粘贴。
QString mimeType();

void set(const QString &stagingRoot, const QStringList &relativePaths);
ArchiveClipboardPayload get();
bool hasValidPayload();

} // namespace ArchiveClipboard

#endif // QARCHIVER_UI_SERVICES_ARCHIVECLIPBOARD_H
