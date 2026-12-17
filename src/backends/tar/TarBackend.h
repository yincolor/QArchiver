#ifndef TARBACKEND_H
#define TARBACKEND_H

// QArchiver / 小Q解压
// Tar family backend implemented with the bundled 7-Zip helper.
// 使用内置 7-Zip 辅助程序实现的 tar 系列后端。

#include "backends/ArchiveBackend.h"

#include <QTemporaryDir>

#include <memory>

// Backend for .tar, .tar.gz/.tgz, .tar.xz/.txz, .tar.bz2/.tbz2 and
// .tar.zst/.tzst (design doc 4.2/5.1/5.2).  Tar container operations are
// delegated to the bundled 7-Zip helper; the zstd stream layer for .tar.zst is
// handled in-process by the vendored zstd library.  Compressed tar files are
// single-stream formats, so extraction/listing happens in two stages through a
// temporary uncompressed .tar.
// .tar、.tar.gz/.tgz、.tar.xz/.txz、.tar.bz2/.tbz2 以及 .tar.zst/.tzst
// 后端（设计文档 4.2/5.1/5.2）。tar 容器操作委托内置 7-Zip 辅助程序；
// .tar.zst 的 zstd 流层由内置 zstd 库在进程内处理。压缩 tar 是单流格式，
// 因此解压/列表通过临时未压缩 .tar 分两阶段完成。
class TarBackend : public ArchiveBackend {
    Q_OBJECT
public:
    explicit TarBackend(ArchiveFormat fmt = ArchiveFormat::Tar, QObject *parent = nullptr);

    void openArchive(const QString &filePath) override;
    void listContents(const ListOptions &options = {}) override;
    void extract(const ExtractOptions &options) override;
    void compress(const CompressOptions &options) override;
    void addFiles(const AddFilesOptions &options) override;
    void deleteFiles(const DeleteFilesOptions &options) override;
    void renameEntry(const RenameEntryOptions &options) override;
    void testArchive(const TestOptions &options = {}) override;
    void closeArchive() override;

    ArchiveFormat format() const override { return m_format; }
    QString nameEncoding() const override { return m_nameEncoding; }
    bool isReadOnly() const override { return false; }
    bool supportsEncryption() const override { return false; }
    bool supportsVolume() const override { return false; }
    bool supportsAppend() const override;

private:
    enum class InnerTarResult {
        Ok,
        Cancelled,
        Failed
    };

    bool isCompressed() const;
    QString compressionSwitch() const;
    // Validate and normalize compression level; return -1 to omit
    // 校验并规范化压缩级别；返回 -1 表示省略该参数
    int validateCompressionLevel(int level) const;
    // Extract the single .tar member from a compressed tar stream into
    // @p outerDir.  Returns the path of the inner tar on success.
    // 从压缩 tar 流中把唯一的 .tar 成员解压到 @p outerDir；
    // 成功时返回内部 tar 的路径。
    InnerTarResult extractInnerTar(const QString &sevenZip,
                                   const QString &outerDir,
                                   QString &innerTarPath,
                                   QString &errorText);
    // Return the uncompressed inner tar, reusing the previously extracted
    // copy while the outer archive's size and modification time are unchanged.
    // 返回未压缩的内层 tar；外层压缩包大小与修改时间未变时复用上次的结果。
    InnerTarResult resolveInnerTar(const QString &sevenZip,
                                   QString &innerTarPath,
                                   QString &errorText);
    ArchiveFormat m_format;
    QList<ArchiveEntry> m_entries;   // Cached entry list for progress calculation / 缓存的条目列表，用于进度计算
    QString m_nameEncoding = QStringLiteral("UTF-8");

    // Session cache for the two-stage compressed-tar path: listing, testing
    // and extraction no longer decompress the outer stream each time.
    // 压缩 tar 两阶段路径的会话缓存：列表、测试与解压不再每次都解压外层流。
    std::unique_ptr<QTemporaryDir> m_innerTarDir;
    QString m_innerTarPath;
    qint64 m_innerTarSize = -1;
    qint64 m_innerTarMtime = 0;
};

#endif // TARBACKEND_H
