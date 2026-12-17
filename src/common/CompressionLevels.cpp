// QArchiver / 小Q解压
// Compression-level preset tables and legacy value mapping.
// 压缩级别预设表与旧数值映射。

#include "common/CompressionLevels.h"

#include <cstdlib>

namespace CompressionLevels {

const QList<int> &allPresets()
{
    static const QList<int> presets{0, 1, 3, 6, 7, 9};
    return presets;
}

const QList<int> &presetsForFormat(ArchiveFormat fmt)
{
    // Compressed streams and compressed tar variants use 1-9: level 0 ("store")
    // is not supported there.
    // 压缩流与压缩 tar 使用 1-9，不支持“仅存储”级别 0。
    static const QList<int> compressedPresets{1, 3, 6, 7, 9};
    static const QList<int> empty;

    switch (fmt) {
    case ArchiveFormat::Zip:
    case ArchiveFormat::SevenZip:
    case ArchiveFormat::Rar4:
    case ArchiveFormat::Rar5:
        return allPresets();
    case ArchiveFormat::TarGz:
    case ArchiveFormat::TarBz2:
    case ArchiveFormat::TarXz:
    case ArchiveFormat::TarZst:
    case ArchiveFormat::Gzip:
    case ArchiveFormat::Bzip2:
    case ArchiveFormat::Xz:
    case ArchiveFormat::Zstd:
        return compressedPresets;
    case ArchiveFormat::Tar:
        return empty;
    default:
        return allPresets();
    }
}

bool formatSupportsLevel(ArchiveFormat fmt)
{
    return !presetsForFormat(fmt).isEmpty();
}

int nearestPreset(ArchiveFormat fmt, int level)
{
    const QList<int> &presets = presetsForFormat(fmt);
    // Formats without a level still need a stable value to display in a
    // disabled control and to keep when the user switches formats.
    // 无级别格式仍需一个稳定值，用于置灰显示及切换格式时保留。
    const QList<int> &candidates = presets.isEmpty() ? allPresets() : presets;

    int best = candidates.first();
    int bestDistance = std::abs(level - best);
    for (int candidate : candidates) {
        const int distance = std::abs(level - candidate);
        if (distance < bestDistance) {
            best = candidate;
            bestDistance = distance;
        }
    }
    return best;
}

} // namespace CompressionLevels
