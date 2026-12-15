// QArchiver / 小Q解压
// Properties dialog rows and layout.
// 属性对话框条目与布局。

#include "ui/dialogs/ArchivePropertiesDialog.h"

#include "ui/icons/FileTypeHelper.h"
#include "ui/icons/IconUtils.h"

#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>
#include <QSize>

namespace {

QString sizeText(qint64 bytes, bool valid = true)
{
    return valid ? QLocale().formattedDataSize(bytes) : QStringLiteral("-");
}

QString ratioText(double ratio)
{
    return ratio >= 0.0 ? QStringLiteral("%1%").arg(ratio, 0, 'f', 1)
                        : QStringLiteral("-");
}

QString modifiedText(const QDateTime &dt)
{
    return dt.isValid()
        ? dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
        : QStringLiteral("-");
}

QString formatText(ArchiveFormat format)
{
    return format == ArchiveFormat::Unknown
        ? QStringLiteral("-") : FileTypeHelper::formatLabel(format);
}

} // namespace

ArchivePropertiesDialog::ArchivePropertiesDialog(
    QWidget *parent, const QString &title,
    const QList<QPair<QString, QString>> &rows)
    : QDialog(parent)
{
    setWindowTitle(title);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setMinimumWidth(460);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(10);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(6);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for (const auto &row : rows) {
        auto *key = new QLabel(row.first, this);
        key->setObjectName(QStringLiteral("PropertiesKey"));
        auto *value = new QLabel(row.second, this);
        value->setObjectName(QStringLiteral("PropertiesValue"));
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setWordWrap(true);
        form->addRow(key, value);
    }
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (auto *close = buttons->button(QDialogButtonBox::Close)) {
        close->setText(tr("Close"));
        close->setIcon(Icons::aero(QStringLiteral("yes.ico")));
        close->setIconSize(QSize(16, 16));
    }
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void ArchivePropertiesDialog::showArchive(QWidget *parent,
                                          const ArchiveStats &stats)
{
    const QFileInfo info(stats.archivePath);
    QList<QPair<QString, QString>> rows;
    rows << qMakePair(tr("Name:"), info.fileName())
         << qMakePair(tr("Path:"), QFileInfo(stats.archivePath).absoluteFilePath())
         << qMakePair(tr("Format:"), formatText(stats.format))
         << qMakePair(tr("Size:"), sizeText(stats.archiveSize, info.exists()))
         << qMakePair(tr("Modified:"), modifiedText(stats.modified))
         << qMakePair(tr("Contents:"),
                      tr("%1 files, %2 folders")
                          .arg(stats.fileCount).arg(stats.folderCount))
         << qMakePair(tr("Unpacked:"), sizeText(stats.unpackedSize))
         << qMakePair(tr("Packed:"),
                      sizeText(stats.packedSize, stats.hasPackedSize))
         << qMakePair(tr("Ratio:"), ratioText(stats.ratio))
         << qMakePair(tr("Encrypted:"), stats.encrypted ? tr("Yes") : tr("No"))
         << qMakePair(tr("Name encoding:"), stats.nameEncoding);
    if (!stats.backendName.isEmpty()) {
        rows << qMakePair(tr("Backend:"), stats.backendName);
    }
    rows << qMakePair(tr("Capabilities:"), ArchiveInfo::capabilitiesText(stats));
    if (!stats.canModify) {
        rows << qMakePair(tr("Modification:"), tr("Read-only"));
    }

    ArchivePropertiesDialog dialog(
        parent, tr("Archive Properties - %1").arg(info.fileName()), rows);
    dialog.exec();
}

void ArchivePropertiesDialog::showEntry(QWidget *parent,
                                        const QString &archivePath,
                                        const ArchiveEntry &entry)
{
    QString path = entry.path;
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    const QString name = QFileInfo(path).fileName();
    QList<QPair<QString, QString>> rows;
    rows << qMakePair(tr("Name:"), name.isEmpty() ? path : name)
         << qMakePair(tr("Archive:"), QFileInfo(archivePath).fileName())
         << qMakePair(tr("Path:"), path)
         << qMakePair(tr("Type:"), FileTypeHelper::description(name, entry.isDir))
         << qMakePair(tr("Size:"), entry.isDir ? QStringLiteral("-")
                                               : sizeText(entry.size))
         << qMakePair(tr("Packed:"), entry.isDir ? QStringLiteral("-")
                                                 : sizeText(entry.packedSize, entry.packedSize > 0))
         << qMakePair(tr("Ratio:"), [&]() {
                if (entry.isDir || entry.size <= 0 || entry.packedSize <= 0) {
                    return QStringLiteral("-");
                }
                return ratioText((1.0 - static_cast<double>(entry.packedSize)
                                        / static_cast<double>(entry.size)) * 100.0);
            }())
         << qMakePair(tr("Modified:"), modifiedText(entry.mtime))
         << qMakePair(tr("Encrypted:"), entry.isEncrypted ? tr("Yes") : tr("No"));
    if (entry.isSymLink) {
        rows << qMakePair(tr("Link target:"),
                          entry.linkTarget.isEmpty() ? QStringLiteral("-")
                                                     : entry.linkTarget);
    }
    if (entry.isHardLink) {
        rows << qMakePair(tr("Hard link target:"),
                          entry.hardLinkTarget.isEmpty() ? QStringLiteral("-")
                                                         : entry.hardLinkTarget);
    }

    ArchivePropertiesDialog dialog(
        parent, tr("Entry Properties - %1").arg(name.isEmpty() ? path : name),
        rows);
    dialog.exec();
}

void ArchivePropertiesDialog::showEntries(QWidget *parent,
                                          const QString &archivePath,
                                          const QList<ArchiveEntry> &entries)
{
    int files = 0;
    int folders = 0;
    qint64 unpacked = 0;
    qint64 packed = 0;
    bool hasPacked = false;
    bool encrypted = false;
    for (const ArchiveEntry &entry : entries) {
        if (entry.isDir) {
            ++folders;
        } else {
            ++files;
            unpacked += entry.size;
            if (entry.packedSize > 0) {
                hasPacked = true;
                packed += entry.packedSize;
            }
        }
        encrypted = encrypted || entry.isEncrypted;
    }
    const double ratio = hasPacked && packed > 0 && unpacked > 0
        ? (1.0 - static_cast<double>(packed) / static_cast<double>(unpacked)) * 100.0
        : -1.0;

    QList<QPair<QString, QString>> rows;
    rows << qMakePair(tr("Selected:"),
                      tr("%1 items (%2 files, %3 folders)")
                          .arg(entries.size()).arg(files).arg(folders))
         << qMakePair(tr("Archive:"), QFileInfo(archivePath).fileName())
         << qMakePair(tr("Size:"), sizeText(unpacked))
         << qMakePair(tr("Packed:"), sizeText(packed, hasPacked))
         << qMakePair(tr("Ratio:"), ratioText(ratio))
         << qMakePair(tr("Encrypted:"), encrypted ? tr("Yes") : tr("No"));

    ArchivePropertiesDialog dialog(
        parent, tr("Properties - %1 items selected").arg(entries.size()), rows);
    dialog.exec();
}

QString ArchivePropertiesDialog::summaryText(const ArchiveStats &stats)
{
    QStringList lines;
    lines << QFileInfo(stats.archivePath).fileName()
          << tr("Format: %1").arg(formatText(stats.format))
          << tr("Size: %1").arg(sizeText(stats.archiveSize))
          << tr("Contents: %1 files, %2 folders")
                 .arg(stats.fileCount).arg(stats.folderCount)
          << tr("Unpacked: %1").arg(sizeText(stats.unpackedSize));
    if (stats.hasPackedSize) {
        lines << tr("Ratio: %1").arg(ratioText(stats.ratio));
    }
    if (stats.modified.isValid()) {
        lines << tr("Modified: %1")
                     .arg(stats.modified.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
    }
    lines << tr("Capabilities: %1")
                 .arg(ArchiveInfo::capabilitiesText(stats));
    return lines.join(QLatin1Char('\n'));
}
