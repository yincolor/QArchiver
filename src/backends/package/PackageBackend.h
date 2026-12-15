#ifndef PACKAGEBACKEND_H
#define PACKAGEBACKEND_H

// QArchiver / 小Q解压
// CLI fallback backend for .deb and .rpm packages (used without libarchive).
// .deb 与 .rpm 的命令行回退后端（未启用 libarchive 时使用）。

#include "backends/sevenzip/SevenZipBackend.h"

#include <memory>

class QTemporaryDir;

// Packages are two-layer containers: .deb is an ar archive around data.tar.*
// and control.tar.*, .rpm wraps a (possibly zstd-compressed) cpio payload.
// The bundled 7-Zip already unwraps the outer layer in one extraction, so this
// backend stages the inner payload once and delegates listing/extraction to
// SevenZipBackend.  For .deb the control archive is exposed under DEBIAN/,
// matching file-roller.  With libarchive available the transparent in-process
// LibArchiveBackend is preferred instead.
// 包是两层容器：.deb 是包裹 data.tar.* 与 control.tar.* 的 ar，.rpm 包裹
// （可能经 zstd 压缩的）cpio 载荷。内置 7-Zip 一次解压即可拆出外层，因此本
// 后端先将内层载荷暂存，再把列表/解压委托给 SevenZipBackend。对 .deb，
// control 归档放在 DEBIAN/ 下以与 file-roller 一致。启用 libarchive 时优先
// 使用进程内的 LibArchiveBackend。
class PackageBackend : public SevenZipBackend {
    Q_OBJECT
public:
    explicit PackageBackend(ArchiveFormat fmt, QObject *parent = nullptr);

    void openArchive(const QString &filePath) override;
    void listContents(const ListOptions &options = {}) override;
    void extract(const ExtractOptions &options) override;
    void testArchive(const TestOptions &options) override;
    void closeArchive() override;

    bool isReadOnly() const override { return true; }
    bool supportsEncryption() const override { return false; }
    bool supportsVolume() const override { return false; }
    bool supportsAppend() const override { return false; }

protected:
    bool tolerateSkippedLinks() const override { return true; }

private:
    bool ensurePayload(ArchiveErrorCode *code, QString *error);
    bool buildDebPayload(const QString &outerDir, ArchiveErrorCode *code,
                         QString *error);
    bool extractArchive(const QString &archivePath, const QString &destDir,
                        ArchiveErrorCode *code, QString *error,
                        const QString &archiveType = QString());
    bool createTarFromDirectory(const QString &sourceDir, const QString &tarPath,
                                ArchiveErrorCode *code, QString *error);
    QString findPayload(const QString &dir, bool inner) const;
    QString findDebMember(const QString &dir, bool inner,
                          const QString &baseName) const;

    QString m_sourcePath;
    QString m_payloadPath;
    bool m_payloadReady = false;
    std::unique_ptr<QTemporaryDir> m_payloadDir;
};

#endif // PACKAGEBACKEND_H
