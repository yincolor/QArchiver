// QArchiver / 小Q解压
// ExtractDialog layout, validation and result options.
// ExtractDialog 的布局、校验与结果选项。

#include "ui/dialogs/ExtractDialog.h"

#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QSize>
#include <QFileInfo>

#include "common/FormatRegistry.h"
#include "core/AppSettings.h"
#include "ui/icons/IconUtils.h"

#include <QDir>

ExtractDialog::ExtractDialog(const QString &archivePath, QWidget *parent)
    : QDialog(parent)
    , m_archivePath(archivePath)
{
    setWindowTitle(tr("Extract Archive"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setMinimumWidth(480);

    const QFileInfo fi(archivePath);
    const QString suggestedFolder = FormatRegistry::stripArchiveExtension(
        fi.fileName());

    // Extraction mode: a same-name folder next to the archive (recommended,
    // matching one-click extraction) or directly into the selected directory.
    // 解压方式：在压缩包旁创建同名目录（推荐，与一键解压一致），
    // 或直接解压到所选目录。
    m_modeCombo = new QComboBox(this);
    m_modeCombo->addItem(
        tr("Into a folder named \"%1\" (recommended)").arg(suggestedFolder), 0);
    m_modeCombo->addItem(tr("Directly into the selected directory"), 1);
    m_modeCombo->setCurrentIndex(0);

    auto *modeLabel = new QLabel(tr("Extract method:"), this);
    auto *modeLayout = new QHBoxLayout;
    modeLayout->addWidget(m_modeCombo, 1);

    // Base destination directory; the final path is shown in the preview.
    // 基础目标目录；最终路径在预览中显示。
    auto *destLabel = new QLabel(tr("Extract to:"), this);
    m_destEdit = new QLineEdit(fi.absolutePath(), this);
    auto *browseBtn = new QPushButton(Icons::aero(QStringLiteral("folder.png")),
                                      tr("Browse..."), this);

    auto *destLayout = new QHBoxLayout;
    destLayout->setSpacing(6);
    destLayout->addWidget(m_destEdit);
    destLayout->addWidget(browseBtn);

    m_previewLabel = new QLabel(this);
    m_previewLabel->setObjectName(QStringLiteral("ExtractDestinationPreview"));
    m_previewLabel->setWordWrap(true);
    m_previewLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_preservePathsCheck = new QCheckBox(tr("Preserve directory structure"), this);
    m_preservePathsCheck->setChecked(AppSettings::instance().preservePaths());

    m_openAfterCheck = new QCheckBox(tr("Open destination folder after extraction"), this);
    m_openAfterCheck->setChecked(AppSettings::instance().openDestAfterFinish());

    m_testBeforeCheck = new QCheckBox(tr("Test archive integrity before extraction"), this);
    m_testBeforeCheck->setChecked(false);

    m_overwriteCombo = new QComboBox(this);
    m_overwriteCombo->addItem(tr("Ask"), static_cast<int>(OverwritePolicy::Ask));
    m_overwriteCombo->addItem(tr("Overwrite"), static_cast<int>(OverwritePolicy::Always));
    m_overwriteCombo->addItem(tr("Skip existing"), static_cast<int>(OverwritePolicy::Never));
    m_overwriteCombo->addItem(tr("Auto-rename"), static_cast<int>(OverwritePolicy::Rename));
    const int overwriteIndex = m_overwriteCombo->findData(
        static_cast<int>(AppSettings::instance().overwritePolicy()));
    m_overwriteCombo->setCurrentIndex(overwriteIndex >= 0 ? overwriteIndex : 0);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);
    form->addRow(tr("&Overwrite policy:"), m_overwriteCombo);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setCenterButtons(false);
    if (auto *ok = buttons->button(QDialogButtonBox::Ok)) {
        ok->setIcon(Icons::aero(QStringLiteral("yes.ico")));
        ok->setText(tr("OK"));
        ok->setIconSize(QSize(16, 16));
        ok->setMinimumWidth(75);
    }
    if (auto *cancel = buttons->button(QDialogButtonBox::Cancel)) {
        cancel->setIcon(Icons::aero(QStringLiteral("no.ico")));
        cancel->setText(tr("Cancel"));
        cancel->setIconSize(QSize(16, 16));
        cancel->setMinimumWidth(75);
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(browseBtn, &QPushButton::clicked, this, &ExtractDialog::browseDestDir);
    connect(m_modeCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &ExtractDialog::updateDestinationPreview);
    connect(m_destEdit, &QLineEdit::textChanged,
            this, &ExtractDialog::updateDestinationPreview);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);
    layout->addWidget(modeLabel);
    layout->addLayout(modeLayout);
    layout->addWidget(destLabel);
    layout->addLayout(destLayout);
    layout->addWidget(m_previewLabel);
    layout->addWidget(m_preservePathsCheck);
    layout->addWidget(m_testBeforeCheck);
    layout->addWidget(m_openAfterCheck);
    layout->addLayout(form);
    layout->addWidget(buttons);

    updateDestinationPreview();
}

void ExtractDialog::browseDestDir()
{
    QString dir = QFileDialog::getExistingDirectory(this, tr("Select Destination"),
        m_destEdit->text());
    if (!dir.isEmpty()) {
        m_destEdit->setText(dir);
    }
}

void ExtractDialog::setSelectedFiles(const QStringList &paths)
{
    m_selectedFiles = paths;
    if (!paths.isEmpty()) {
        setWindowTitle(tr("Extract Selected Entries (%1)").arg(paths.size()));
    }
}

QString ExtractDialog::finalDestination() const
{
    const QString baseDir = m_destEdit->text().trimmed();
    if (m_modeCombo->currentData().toInt() == 0) {
        const QString folder = FormatRegistry::stripArchiveExtension(
            QFileInfo(m_archivePath).fileName());
        if (!baseDir.isEmpty() && !folder.isEmpty()) {
            return QDir(baseDir).filePath(folder);
        }
    }
    return baseDir;
}

void ExtractDialog::updateDestinationPreview()
{
    const QString destination = finalDestination();
    m_previewLabel->setText(
        tr("Final destination: %1").arg(QDir::toNativeSeparators(destination)));
}

ExtractOptions ExtractDialog::options() const
{
    ExtractOptions opts;
    opts.destDir = finalDestination();
    opts.selectedFiles = m_selectedFiles;
    opts.preservePaths = m_preservePathsCheck->isChecked();
    opts.openDestAfterFinish = m_openAfterCheck->isChecked();
    opts.testBeforeExtract = m_testBeforeCheck->isChecked();
    opts.overwrite = static_cast<OverwritePolicy>(m_overwriteCombo->currentData().toInt());
    return opts;
}
