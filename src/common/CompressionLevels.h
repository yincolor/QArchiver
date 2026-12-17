#ifndef COMPRESSIONLEVELS_H
#define COMPRESSIONLEVELS_H

// QArchiver / 小Q解压
// Available compression-level presets for each archive format.
// 各压缩格式可用的压缩级别预设档位。

#include <QList>

#include "common/ArchiveConstants.h"

// The UI exposes a small set of named presets instead of raw 0-9 numbers.
// The persisted setting stays an integer (0-9) for backwards compatibility
// with existing configurations and the backend APIs.
// 界面只提供少量具名预设，不再让用户直接填 0-9 数字。
// 持久化设置仍保存 0-9 整数，兼容已有配置与后端接口。
namespace CompressionLevels {

// All preset levels in ascending order: 0, 1, 3, 6, 7, 9.
// 全部预设档位（升序）：0、1、3、6、7、9。
const QList<int> &allPresets();

// Presets that make sense for a format.  An empty list means the format has
// no compression level (plain tar).
// 某格式可用的预设；空列表表示该格式没有压缩级别设置（未压缩 tar）。
const QList<int> &presetsForFormat(ArchiveFormat fmt);

// Whether the format has a user-selectable compression level.
// 该格式是否有可设置的压缩级别。
bool formatSupportsLevel(ArchiveFormat fmt);

// Map an arbitrary legacy level (0-9) to the closest preset for the format.
// Ties prefer the lower (faster) level, e.g. 2 -> 1 and 8 -> 7.
// 把任意旧级别（0-9）映射到该格式最近的预设档位。
// 距离相同时取较低（较快）档位，例如 2 -> 1、8 -> 7。
int nearestPreset(ArchiveFormat fmt, int level);

} // namespace CompressionLevels

#endif // COMPRESSIONLEVELS_H
