#ifndef QARCHIVER_UI_DIALOGS_ARCHIVEPROPERTIESDIALOG_H
#define QARCHIVER_UI_DIALOGS_ARCHIVEPROPERTIESDIALOG_H

// QArchiver / 小Q解压
// Shared read-only properties dialog for archives, one entry and multi-selection.
// 压缩包、单个条目与多选共用的只读属性对话框。

#include <QDialog>
#include <QList>
#include <QPair>
#include <QString>

#include "common/ArchiveEntry.h"
#include "core/ArchiveInfo.h"

class QWidget;

class ArchivePropertiesDialog : public QDialog {
    Q_OBJECT
public:
    static void showArchive(QWidget *parent, const ArchiveStats &stats);
    static void showEntry(QWidget *parent, const QString &archivePath,
                          const ArchiveEntry &entry);
    static void showEntries(QWidget *parent, const QString &archivePath,
                            const QList<ArchiveEntry> &entries);

    // Compact multi-line text used by the modern details pane when no entry is
    // selected.  Kept here so the dialog and pane show identical values.
    // 现代布局详情面板在未选择条目时使用的紧凑多行文本。放在这里以保证对话框
    // 与详情面板显示一致。
    static QString summaryText(const ArchiveStats &stats);

private:
    explicit ArchivePropertiesDialog(
        QWidget *parent, const QString &title,
        const QList<QPair<QString, QString>> &rows);
};

#endif // QARCHIVER_UI_DIALOGS_ARCHIVEPROPERTIESDIALOG_H
