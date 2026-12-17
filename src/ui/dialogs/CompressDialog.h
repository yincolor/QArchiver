#ifndef COMPRESSDIALOG_H
#define COMPRESSDIALOG_H

// QArchiver / 小Q解压
// Dialog for creating a new archive and choosing its options.
// 创建新压缩包并选择选项的对话框。

#include <QDialog>
#include "common/ArchiveOptions.h"
#include "common/ArchiveConstants.h"

class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class CompressionLevelCombo;
class QCheckBox;
class QPushButton;

// New archive creation dialog (design doc 5.2.1/5.2.2).
// 新建压缩包对话框（设计文档 5.2.1/5.2.2）。
class CompressDialog : public QDialog {
    Q_OBJECT
public:
    explicit CompressDialog(const QStringList &sourceFiles, QWidget *parent = nullptr);

    CompressOptions options() const;
    ArchiveFormat selectedFormat() const;

public slots:
    void accept() override;

private slots:
    void browseTarget();
    void onFormatChanged();
    void updateOptionAvailability();

private:
    QStringList m_sourceFiles;
    QLineEdit *m_targetEdit = nullptr;
    QComboBox *m_formatCombo = nullptr;
    CompressionLevelCombo *m_levelCombo = nullptr;
    QLabel *m_levelHint = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QCheckBox *m_encryptHeadersCheck = nullptr;
    QSpinBox *m_volumeSpin = nullptr;
    QComboBox *m_volumeUnit = nullptr;
    QCheckBox *m_followSymlinksCheck = nullptr;
    QCheckBox *m_solidCheck = nullptr;
    QCheckBox *m_storeFullPathCheck = nullptr;
    QLineEdit *m_excludeEdit = nullptr;
};

#endif // COMPRESSDIALOG_H
