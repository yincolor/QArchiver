// QArchiver / 小Q解压
// CLI fallback backend for .deb and .rpm packages.
// .deb 与 .rpm 包的命令行回退后端。

#include "backends/package/PackageBackend.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QScopedValueRollback>
#include <QTemporaryDir>

#include "utils/FileUtils.h"
#include "utils/Logger.h"
#include "utils/ProcessRunner.h"

namespace {

bool isRpmPayloadName(const QString &name)
{
    return name.contains(QLatin1String(".cpio"));
}

bool isDebMemberName(const QString &name, const QString &baseName)
{
    return name == baseName || name.startsWith(baseName + QLatin1Char('.'));
}

bool needsInnerExtraction(ArchiveFormat fmt, const QString &name)
{
    if (fmt == ArchiveFormat::Deb) {
        if (name.endsWith(QLatin1String(".tar"), Qt::CaseInsensitive)) {
            return false;
        }
        return name.contains(QLatin1String(".tar."), Qt::CaseInsensitive);
    }
    if (name.endsWith(QLatin1String(".cpio"), Qt::CaseInsensitive)) {
        return false;
    }
    return name.contains(QLatin1String(".cpio."), Qt::CaseInsensitive);
}

} // namespace

PackageBackend::PackageBackend(ArchiveFormat fmt, QObject *parent)
    : SevenZipBackend(fmt, parent)
{
}

void PackageBackend::openArchive(const QString &filePath)
{
    m_payloadDir.reset();
    m_payloadPath.clear();
    m_payloadReady = false;
    m_sourcePath.clear();

    SevenZipBackend::openArchive(filePath);
    if (m_isOpen) {
        m_sourcePath = m_archivePath;
    }
}

bool PackageBackend::extractArchive(const QString &archivePath,
                                    const QString &destDir,
                                    ArchiveErrorCode *code,
                                    QString *error,
                                    const QString &archiveType)
{
    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        *code = ArchiveErrorCode::ToolNotFound;
        *error = tr("7z tool not found");
        return false;
    }
    QDir().mkpath(destDir);

    QStringList args;
    args << QStringLiteral("x");
    if (!archiveType.isEmpty()) {
        // Force the raw ar view for .deb: 7-Zip's implicit deb handler only
        // exposes data.tar.* and hides control.tar.*/debian-binary.
        // 对 .deb 强制使用原始 ar 视图：7-Zip 内置的 deb 处理只暴露
        // data.tar.*，会隐藏 control.tar.* 与 debian-binary。
        args << QStringLiteral("-t") + archiveType;
    }
    args << QStringLiteral("-o") + destDir
         << QStringLiteral("-y")
         << QStringLiteral("-sccUTF-8")
         << QStringLiteral("-p")
         << QStringLiteral("--") << archivePath;

    LOG_DEBUG("PackageBackend", "Extract: %s",
              ProcessRunner::maskedCommand(sevenZip, args).toUtf8().constData());

    const ProcessResult result = ProcessRunner::run(
        sevenZip, args, QString(), QProcessEnvironment(),
        QString(), 300000, &m_cancelRequested);

    if (result.cancelled) {
        *code = ArchiveErrorCode::Cancelled;
        *error = tr("Operation cancelled");
        return false;
    }
    if (!result.started) {
        *code = ArchiveErrorCode::ToolNotFound;
        *error = tr("Failed to start 7z");
        return false;
    }
    if (!result.success()) {
        *code = ArchiveErrorCode::Unknown;
        *error = tr("Extraction failed: %1").arg(result.stdErr.trimmed());
        return false;
    }
    return true;
}

bool PackageBackend::createTarFromDirectory(const QString &sourceDir,
                                             const QString &tarPath,
                                             ArchiveErrorCode *code,
                                             QString *error)
{
    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        *code = ArchiveErrorCode::ToolNotFound;
        *error = tr("7z tool not found");
        return false;
    }
    QFile::remove(tarPath);

    QStringList args;
    args << QStringLiteral("a")
         << QStringLiteral("-ttar")
         << QStringLiteral("-snl")
         << QStringLiteral("-y")
         << QStringLiteral("-sccUTF-8")
         << QStringLiteral("--") << tarPath << QStringLiteral(".");

    LOG_DEBUG("PackageBackend", "Create tar: %s",
              ProcessRunner::maskedCommand(sevenZip, args).toUtf8().constData());

    const ProcessResult result = ProcessRunner::run(
        sevenZip, args, QString(), QProcessEnvironment(),
        sourceDir, 300000, &m_cancelRequested);

    if (result.cancelled) {
        *code = ArchiveErrorCode::Cancelled;
        *error = tr("Operation cancelled");
        return false;
    }
    if (!result.started) {
        *code = ArchiveErrorCode::ToolNotFound;
        *error = tr("Failed to start 7z");
        return false;
    }
    if (!result.success()) {
        *code = ArchiveErrorCode::Unknown;
        *error = tr("Failed to stage package view: %1").arg(result.stdErr.trimmed());
        return false;
    }
    return true;
}

QString PackageBackend::findDebMember(const QString &dir, bool inner,
                                      const QString &baseName) const
{
    QString best;
    QDirIterator it(dir, QDir::Files | QDir::Hidden,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString name = QFileInfo(path).fileName();
        if (!isDebMemberName(name, baseName)) {
            continue;
        }
        if (inner && !name.endsWith(QLatin1String(".tar"), Qt::CaseInsensitive)) {
            continue;
        }
        // Prefer the already-unwrapped inner archive over a compressed layer.
        // 优先选择已经解开的内层归档而不是压缩层。
        if (!needsInnerExtraction(ArchiveFormat::Deb, name)) {
            return path;
        }
        if (best.isEmpty()) {
            best = path;
        }
    }
    return best;
}

bool PackageBackend::buildDebPayload(const QString &outerDir,
                                     ArchiveErrorCode *code, QString *error)
{
    // Locate and unwrap data.tar.* and control.tar.*.
    // 定位并解开 data.tar.* 与 control.tar.*。
    QString dataPath = findDebMember(outerDir, false, QStringLiteral("data.tar"));
    if (dataPath.isEmpty()) {
        *code = ArchiveErrorCode::CorruptedArchive;
        *error = tr("Package payload not found");
        return false;
    }
    if (needsInnerExtraction(ArchiveFormat::Deb, QFileInfo(dataPath).fileName())) {
        const QString innerDir = QDir(outerDir).filePath(QStringLiteral("data-inner"));
        if (!extractArchive(dataPath, innerDir, code, error)) {
            return false;
        }
        const QString inner = findDebMember(innerDir, true, QStringLiteral("data.tar"));
        if (!inner.isEmpty()) {
            dataPath = inner;
        }
    }

    QString controlPath = findDebMember(outerDir, false, QStringLiteral("control.tar"));
    if (!controlPath.isEmpty()
        && needsInnerExtraction(ArchiveFormat::Deb, QFileInfo(controlPath).fileName())) {
        const QString innerDir = QDir(outerDir).filePath(QStringLiteral("control-inner"));
        if (!extractArchive(controlPath, innerDir, code, error)) {
            return false;
        }
        const QString inner = findDebMember(innerDir, true, QStringLiteral("control.tar"));
        if (!inner.isEmpty()) {
            controlPath = inner;
        }
    }

    // Stage both inner archives into one tree: payload at the root and control
    // members under DEBIAN/, then wrap it as an uncompressed tar so the shared
    // SevenZipBackend listing/extraction path can run unchanged.
    // 将两个内层归档暂存到同一目录树：载荷在根目录，控制信息放在 DEBIAN/ 下，
    // 再打包为未压缩 tar，以便复用 SevenZipBackend 的列表/解压流程。
    const QString mergedDir = QDir(outerDir).filePath(QStringLiteral("merged"));
    if (!extractArchive(dataPath, mergedDir, code, error)) {
        return false;
    }
    if (!controlPath.isEmpty()) {
        const QString controlDest = QDir(mergedDir).filePath(QStringLiteral("DEBIAN"));
        if (!QDir().mkpath(controlDest)) {
            *code = ArchiveErrorCode::PermissionDenied;
            *error = tr("Cannot create a temporary directory");
            return false;
        }
        if (!extractArchive(controlPath, controlDest, code, error)) {
            return false;
        }
    }

    const QString tarPath = QDir(outerDir).filePath(QStringLiteral("deb-view.tar"));
    if (!createTarFromDirectory(mergedDir, tarPath, code, error)) {
        return false;
    }
    m_payloadPath = tarPath;
    m_payloadReady = true;
    LOG_INFO("PackageBackend", "Prepared deb payload view for %s",
             m_sourcePath.toUtf8().constData());
    return true;
}

QString PackageBackend::findPayload(const QString &dir, bool inner) const
{
    QString best;
    QDirIterator it(dir, QDir::Files | QDir::Hidden,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString name = QFileInfo(path).fileName();
        bool matches = isRpmPayloadName(name);
        if (inner) {
            matches = matches
                && name.endsWith(QLatin1String(".cpio"), Qt::CaseInsensitive);
        }
        if (!matches) {
            continue;
        }
        // Prefer the already-unwrapped inner archive over a compressed layer.
        // 优先选择已经解开的内层归档而不是压缩层。
        if (!needsInnerExtraction(m_format, name)) {
            return path;
        }
        if (best.isEmpty()) {
            best = path;
        }
    }
    return best;
}

bool PackageBackend::ensurePayload(ArchiveErrorCode *code, QString *error)
{
    if (m_payloadReady && QFileInfo::exists(m_payloadPath)) {
        return true;
    }
    if (m_sourcePath.isEmpty()) {
        *code = ArchiveErrorCode::Unknown;
        *error = tr("Archive not opened");
        return false;
    }

    m_payloadDir = std::make_unique<QTemporaryDir>(
        QDir(QDir::tempPath()).filePath(QStringLiteral("qarchiver-package-XXXXXX")));
    if (!m_payloadDir->isValid()) {
        *code = ArchiveErrorCode::PermissionDenied;
        *error = tr("Cannot create a temporary directory");
        return false;
    }

    const QString outerDir = m_payloadDir->path();
    const QString outerType = m_format == ArchiveFormat::Deb
        ? QStringLiteral("Ar") : QString();
    if (!extractArchive(m_sourcePath, outerDir, code, error, outerType)) {
        return false;
    }

    if (m_format == ArchiveFormat::Deb) {
        return buildDebPayload(outerDir, code, error);
    }

    QString payload = findPayload(outerDir, false);
    if (payload.isEmpty()) {
        *code = ArchiveErrorCode::CorruptedArchive;
        *error = tr("Package payload not found");
        return false;
    }

    if (needsInnerExtraction(m_format, QFileInfo(payload).fileName())) {
        const QString innerDir = QDir(outerDir).filePath(QStringLiteral("inner"));
        if (!extractArchive(payload, innerDir, code, error)) {
            return false;
        }
        const QString inner = findPayload(innerDir, true);
        if (!inner.isEmpty()) {
            payload = inner;
        }
    }

    m_payloadPath = payload;
    m_payloadReady = true;
    LOG_INFO("PackageBackend", "Prepared %s payload for %s",
             formatToString(m_format).toUtf8().constData(),
             m_sourcePath.toUtf8().constData());
    return true;
}

void PackageBackend::listContents(const ListOptions &options)
{
    if (!m_isOpen) {
        emit errorOccurred(ArchiveErrorCode::Unknown, tr("Archive not opened"));
        return;
    }
    ArchiveErrorCode code = ArchiveErrorCode::Unknown;
    QString error;
    if (!ensurePayload(&code, &error)) {
        emit errorOccurred(code, error);
        return;
    }
    QScopedValueRollback<QString> restore(m_archivePath, m_payloadPath);
    SevenZipBackend::listContents(options);
}

void PackageBackend::extract(const ExtractOptions &options)
{
    if (!m_isOpen) {
        emit errorOccurred(ArchiveErrorCode::Unknown, tr("Archive not opened"));
        return;
    }
    ArchiveErrorCode code = ArchiveErrorCode::Unknown;
    QString error;
    if (!ensurePayload(&code, &error)) {
        emit errorOccurred(code, error);
        return;
    }
    QScopedValueRollback<QString> restore(m_archivePath, m_payloadPath);
    SevenZipBackend::extract(options);
}

void PackageBackend::testArchive(const TestOptions &options)
{
    if (!m_isOpen) {
        emit errorOccurred(ArchiveErrorCode::Unknown, tr("Archive not opened"));
        return;
    }
    ArchiveErrorCode code = ArchiveErrorCode::Unknown;
    QString error;
    if (!ensurePayload(&code, &error)) {
        emit errorOccurred(code, error);
        return;
    }
    QScopedValueRollback<QString> restore(m_archivePath, m_payloadPath);
    SevenZipBackend::testArchive(options);
}

void PackageBackend::closeArchive()
{
    m_payloadDir.reset();
    m_payloadPath.clear();
    m_payloadReady = false;
    m_sourcePath.clear();
    SevenZipBackend::closeArchive();
}
