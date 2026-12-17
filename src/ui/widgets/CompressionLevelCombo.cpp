// QArchiver / 小Q解压
// Described compression-level preset selector shared by the dialogs.
// 压缩级别预设下拉框，供偏好设置与压缩对话框共用。

#include "ui/widgets/CompressionLevelCombo.h"

#include "common/CompressionLevels.h"

#include <QSignalBlocker>

namespace {

QString levelLabel(int level)
{
    switch (level) {
    case 0: return CompressionLevelCombo::tr("Store (no compression)");
    case 1: return CompressionLevelCombo::tr("Fastest");
    case 3: return CompressionLevelCombo::tr("Fast");
    case 6: return CompressionLevelCombo::tr("Standard (recommended)");
    case 7: return CompressionLevelCombo::tr("High compression");
    case 9: return CompressionLevelCombo::tr("Maximum compression");
    default: return QString::number(level);
    }
}

} // namespace

CompressionLevelCombo::CompressionLevelCombo(QWidget *parent)
    : QComboBox(parent)
{
    setSizeAdjustPolicy(QComboBox::AdjustToContents);
    rebuild();
}

void CompressionLevelCombo::setFormat(ArchiveFormat fmt)
{
    m_format = fmt;
    rebuild();
}

void CompressionLevelCombo::setLevel(int level)
{
    m_level = level;
    const int index = findData(CompressionLevels::nearestPreset(m_format, m_level));
    if (index >= 0) {
        setCurrentIndex(index);
        m_level = itemData(index).toInt();
    }
}

int CompressionLevelCombo::level() const
{
    return m_level;
}

bool CompressionLevelCombo::isLevelSupported() const
{
    return CompressionLevels::formatSupportsLevel(m_format);
}

void CompressionLevelCombo::rebuild()
{
    const QList<int> &presets = CompressionLevels::presetsForFormat(m_format);
    // Plain tar has no level; keep showing a normal preset list while the
    // control is disabled so the row does not look empty.
    // 普通 tar 没有级别；置灰时仍显示常规档位，避免该行看起来是空控件。
    const QList<int> &items = presets.isEmpty()
        ? CompressionLevels::allPresets()
        : presets;

    const QSignalBlocker blocker(this);
    clear();
    for (int level : items) {
        addItem(levelLabel(level), level);
    }
    setEnabled(!presets.isEmpty());

    const int target = CompressionLevels::nearestPreset(m_format, m_level);
    const int index = findData(target);
    if (index >= 0) {
        setCurrentIndex(index);
        m_level = itemData(index).toInt();
    }
}
