#ifndef COMPRESSIONLEVELCOMBO_H
#define COMPRESSIONLEVELCOMBO_H

// QArchiver / 小Q解压
// Described compression-level preset selector shared by the dialogs.
// 压缩级别预设下拉框，供偏好设置与压缩对话框共用。

#include <QComboBox>

#include "common/ArchiveConstants.h"

class CompressionLevelCombo : public QComboBox {
    Q_OBJECT
public:
    explicit CompressionLevelCombo(QWidget *parent = nullptr);

    // Rebuild the presets for the format and disable the control when the
    // format has no compression level (plain tar).
    // 按格式重建预设；格式无压缩级别（普通 tar）时置灰。
    void setFormat(ArchiveFormat fmt);

    // Select the nearest preset for the current format and remember the value.
    // 在当前格式下选择最近的预设档位并记住该值。
    void setLevel(int level);
    int level() const;

    bool isLevelSupported() const;

private:
    void rebuild();

    ArchiveFormat m_format = ArchiveFormat::Zip;
    int m_level = 6;
};

#endif // COMPRESSIONLEVELCOMBO_H
