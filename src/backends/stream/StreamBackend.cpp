// QArchiver / 小Q解压
// StreamBackend compression, extraction and single-member listing.
// StreamBackend 的压缩、解压与单条目列表。

#include "backends/stream/StreamBackend.h"

#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryFile>

#include "backends/zstd/ZstdCodec.h"
#include "utils/FileUtils.h"
#include "utils/Logger.h"
#include "utils/ProcessRunner.h"

StreamBackend::StreamBackend(ArchiveFormat fmt, QObject *parent)
    : ArchiveBackend(parent)
    , m_format(fmt)
{
}

QString StreamBackend::sevenZipPath() const
{
    return ProcessRunner::resolveToolPath(QStringLiteral("7z"));
}

QString StreamBackend::inferInternalName() const
{
    QFileInfo info(m_archivePath);
    QString baseName = info.fileName();
    if (baseName.endsWith(QStringLiteral(".gz"), Qt::CaseInsensitive)) {
        baseName.chop(3);
    } else if (baseName.endsWith(QStringLiteral(".bz2"), Qt::CaseInsensitive)) {
        baseName.chop(4);
    } else if (baseName.endsWith(QStringLiteral(".xz"), Qt::CaseInsensitive)) {
        baseName.chop(3);
    } else if (baseName.endsWith(QStringLiteral(".zst"), Qt::CaseInsensitive)) {
        baseName.chop(4);
    }
    if (baseName.isEmpty()) {
        baseName = QStringLiteral("output");
    }
    return baseName;
}

qint64 StreamBackend::queryUncompressedSize() const
{
    if (m_format == ArchiveFormat::Zstd) {
        return ZstdCodec::frameContentSize(m_archivePath);
    }

    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        return -1;
    }

    const ProcessResult result = ProcessRunner::run(
        sevenZip,
        {QStringLiteral("l"), QStringLiteral("-slt"),
         QStringLiteral("-sccUTF-8"), QStringLiteral("--"), m_archivePath},
        QString(), QProcessEnvironment(), QString(), 30000);

    if (!result.success()) {
        return -1;
    }

    // The entry block contains "Size = <uncompressed>" and "Packed Size =".
    // 条目块包含 "Size = <解压后大小>" 与 "Packed Size ="。
    static const QRegularExpression sizeRe(
        QStringLiteral("^Size\\s*=\\s*(\\d+)$"));
    static const QRegularExpression packedRe(
        QStringLiteral("^Packed Size\\s*=\\s*(\\d+)$"));

    qint64 size = -1;
    const QStringList lines = result.stdOut.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const auto packed = packedRe.match(line.trimmed());
        if (packed.hasMatch()) {
            // We are inside an entry block; the preceding "Size" is the
            // uncompressed size.
            // 当前位于条目块内，前面的 "Size" 即解压后大小。
            break;
        }
        const auto match = sizeRe.match(line.trimmed());
        if (match.hasMatch()) {
            size = match.captured(1).toLongLong();
        }
    }
    return size;
}

void StreamBackend::openArchive(const QString &filePath)
{
    const QFileInfo info(filePath);
    if (!info.exists()) {
        emit errorOccurred(ArchiveErrorCode::FileNotFound,
                           tr("File not found: %1").arg(filePath));
        return;
    }
    if (!info.isReadable()) {
        emit errorOccurred(ArchiveErrorCode::PermissionDenied,
                           tr("File is not readable: %1").arg(filePath));
        return;
    }
    m_archivePath = filePath;
    m_isOpen = true;
    m_entry.path = inferInternalName();
    m_entry.size = info.size();
    emit archiveOpened(filePath);
}

void StreamBackend::listContents(const ListOptions &)
{
    if (!m_isOpen) {
        emit errorOccurred(ArchiveErrorCode::Unknown, tr("Archive not opened"));
        return;
    }

    QElapsedTimer timer;
    timer.start();
    m_entry.path = inferInternalName();
    const qint64 size = queryUncompressedSize();
    if (size >= 0) {
        m_entry.size = size;
    }
    LOG_INFO("StreamBackend",
             "Listed %s from %s (stored size %lld, %lld ms)",
             m_entry.path.toUtf8().constData(),
             m_archivePath.toUtf8().constData(),
             static_cast<long long>(m_entry.size),
             static_cast<long long>(timer.elapsed()));
    emit fileListReady({m_entry});
}

void StreamBackend::extractZstd(const ExtractOptions &options)
{
    QDir().mkpath(options.destDir);
    const QString tempDir = FileUtils::createTempExtractDir(options.destDir);
    const QString tempFile = QDir(tempDir).filePath(QStringLiteral("stream.out"));

    const auto cancel = [this]() { return isCancelled(); };
    const auto progress = [this](qint64 done, qint64 total) {
        const int percent = total > 0
            ? qBound(0, static_cast<int>(done * 100 / total), 100)
            : 0;
        emit progressChanged(percent, 100, percent, -1);
    };

    QString errorText;
    const ZstdCodec::Result result = ZstdCodec::decompressFile(
        m_archivePath, tempFile, cancel, progress, &errorText);
    if (result == ZstdCodec::Result::Cancelled) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::Cancelled, tr("Operation cancelled"));
        return;
    }
    if (result == ZstdCodec::Result::Error) {
        LOG_DEBUG("StreamBackend", "zstd extraction failed for %s: %s",
                  m_archivePath.toUtf8().constData(),
                  errorText.toUtf8().constData());
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::CorruptedArchive,
                           errorText.isEmpty()
                               ? tr("Decompression failed (corrupted stream)")
                               : errorText);
        return;
    }

    QString destPath = QDir(options.destDir).filePath(inferInternalName());
    if (QFileInfo::exists(destPath) || QFileInfo(destPath).isSymLink()) {
        switch (options.overwrite) {
        case OverwritePolicy::Never:
            FileUtils::removeTemporaryDirectory(tempDir);
            emit progressChanged(100, 100, 100, -1);
            emit operationFinished(true, tr("Decompression completed"));
            return;
        case OverwritePolicy::Rename:
            destPath = FileUtils::uniqueDestinationPath(destPath);
            break;
        case OverwritePolicy::Ask:
        case OverwritePolicy::Always:
            QFile::remove(destPath);
            break;
        }
    }

    if (!FileUtils::moveFileAtomically(tempFile, destPath)) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::Unknown,
                           tr("Failed to move extracted file to %1").arg(destPath));
        return;
    }
    FileUtils::removeTemporaryDirectory(tempDir);

    emit progressChanged(100, 100, 100, -1);
    emit operationFinished(true, tr("Decompression completed"));
}

void StreamBackend::extract(const ExtractOptions &options)
{
    if (!m_isOpen) {
        emit errorOccurred(ArchiveErrorCode::Unknown, tr("Archive not opened"));
        return;
    }
    if (m_format == ArchiveFormat::Zstd) {
        extractZstd(options);
        return;
    }

    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        emit errorOccurred(ArchiveErrorCode::ToolNotFound, tr("7z tool not found"));
        return;
    }

    QDir().mkpath(options.destDir);
    const QString tempDir = FileUtils::createTempExtractDir(options.destDir);

    QStringList args;
    args << QStringLiteral("x")
         << QStringLiteral("-o") + tempDir
         << QStringLiteral("-y")
         << QStringLiteral("-sccUTF-8")
         << QStringLiteral("--") << m_archivePath;

    LOG_DEBUG("StreamBackend", "Extract: %s",
              ProcessRunner::maskedCommand(sevenZip, args).toUtf8().constData());

    const ProcessResult result = ProcessRunner::run(
        sevenZip, args, QString(), QProcessEnvironment(),
        QString(), 0, &m_cancelRequested,
        [this](const QString &line, bool isError) {
            if (!isError && !line.isEmpty()) {
                emit outputReady(line);
                emit progressChanged(50, 1, 0, -1);
            }
        });

    if (result.cancelled) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::Cancelled, tr("Operation cancelled"));
        return;
    }
    if (!result.started) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::ToolNotFound, tr("Failed to start 7z"));
        return;
    }
    if (!result.success()) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::CorruptedArchive,
                           tr("Decompression failed (corrupted stream)"));
        return;
    }

    QStringList extractedFiles;
    QDirIterator it(tempDir, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        extractedFiles << it.next();
    }

    if (extractedFiles.isEmpty()) {
        FileUtils::removeTemporaryDirectory(tempDir);
        emit errorOccurred(ArchiveErrorCode::CorruptedArchive,
                           tr("The stream did not contain any file"));
        return;
    }

    const QString inferredName = inferInternalName();
    int index = 0;
    for (const QString &source : extractedFiles) {
        QString destName = (index == 0 && !inferredName.isEmpty())
            ? inferredName
            : QFileInfo(source).fileName();
        ++index;

        QString destPath = QDir(options.destDir).filePath(destName);
        if (QFileInfo::exists(destPath) || QFileInfo(destPath).isSymLink()) {
            switch (options.overwrite) {
            case OverwritePolicy::Never:
                continue;
            case OverwritePolicy::Rename:
                destPath = FileUtils::uniqueDestinationPath(destPath);
                break;
            case OverwritePolicy::Ask:
            case OverwritePolicy::Always:
                QFile::remove(destPath);
                break;
            }
        }

        if (!FileUtils::moveFileAtomically(source, destPath)) {
            FileUtils::removeTemporaryDirectory(tempDir);
            emit errorOccurred(ArchiveErrorCode::Unknown,
                               tr("Failed to move extracted file to %1").arg(destPath));
            return;
        }
    }
    FileUtils::removeTemporaryDirectory(tempDir);

    emit progressChanged(100, 1, 1, -1);
    emit operationFinished(true, tr("Decompression completed"));
}

void StreamBackend::compressZstd(const CompressOptions &options)
{
    const QFileInfo sourceInfo(options.sourceFiles.first());
    const QFileInfo targetInfo(options.archivePath);
    const QString targetDir = targetInfo.absolutePath();
    if (!QDir().mkpath(targetDir)) {
        emit errorOccurred(ArchiveErrorCode::PermissionDenied,
                           tr("Cannot create target directory: %1").arg(targetDir));
        return;
    }

    QTemporaryFile temp(
        QDir(targetDir).filePath(QStringLiteral(".qarchiver-zstd-XXXXXX")));
    if (!temp.open()) {
        emit errorOccurred(ArchiveErrorCode::PermissionDenied,
                           tr("Cannot create a temporary file next to the target"));
        return;
    }
    const QString tempPath = temp.fileName();
    temp.close();

    LOG_DEBUG("StreamBackend", "Compress zstd: %s -> %s (level %d)",
              sourceInfo.absoluteFilePath().toUtf8().constData(),
              options.archivePath.toUtf8().constData(),
              options.compressionLevel);

    const auto cancel = [this]() { return isCancelled(); };
    const auto progress = [this](qint64 done, qint64 total) {
        const int percent = total > 0
            ? qBound(0, static_cast<int>(done * 100 / total), 100)
            : 0;
        emit progressChanged(percent, 100, percent, -1);
    };

    QString errorText;
    const ZstdCodec::Result result = ZstdCodec::compressFile(
        sourceInfo.absoluteFilePath(), tempPath,
        options.compressionLevel, cancel, progress, &errorText);
    if (result == ZstdCodec::Result::Cancelled) {
        emit errorOccurred(ArchiveErrorCode::Cancelled,
                           tr("Operation cancelled"));
        return;
    }
    if (result == ZstdCodec::Result::Error) {
        emit errorOccurred(
            ArchiveErrorCode::Unknown,
            tr("Compression failed: %1").arg(errorText));
        return;
    }

    temp.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner
                       | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    temp.setAutoRemove(false);
    QFile::remove(options.archivePath);
    if (!FileUtils::moveFileAtomically(tempPath, options.archivePath)) {
        QFile::remove(tempPath);
        emit errorOccurred(ArchiveErrorCode::Unknown,
                           tr("Failed to move compressed file to %1")
                               .arg(options.archivePath));
        return;
    }

    emit progressChanged(100, 100, 100, -1);
    emit operationFinished(true, tr("Compression completed"));
}

void StreamBackend::compress(const CompressOptions &options)
{
    if (options.sourceFiles.size() != 1) {
        emit errorOccurred(
            ArchiveErrorCode::OperationNotSupported,
            tr("A pure compression stream can contain exactly one file."));
        return;
    }
    const QFileInfo sourceInfo(options.sourceFiles.first());
    if (!sourceInfo.exists() || sourceInfo.isDir()) {
        emit errorOccurred(
            ArchiveErrorCode::OperationNotSupported,
            tr("Select exactly one regular file for a single-file compression stream."));
        return;
    }
    if (options.archivePath.trimmed().isEmpty()) {
        emit errorOccurred(ArchiveErrorCode::Unknown,
                           tr("No archive name specified"));
        return;
    }
    if (m_format == ArchiveFormat::Zstd) {
        compressZstd(options);
        return;
    }

    QString typeFlag;
    switch (m_format) {
    case ArchiveFormat::Gzip:  typeFlag = QStringLiteral("-tgzip"); break;
    case ArchiveFormat::Bzip2: typeFlag = QStringLiteral("-tbzip2"); break;
    case ArchiveFormat::Xz:    typeFlag = QStringLiteral("-txz"); break;
    default:
        emit errorOccurred(ArchiveErrorCode::OperationNotSupported,
                           tr("This format cannot be created here"));
        return;
    }

    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        emit errorOccurred(ArchiveErrorCode::ToolNotFound,
                           tr("7z tool not found"));
        return;
    }

    QStringList args;
    args << QStringLiteral("a") << typeFlag << QStringLiteral("-y")
         << QStringLiteral("-sccUTF-8");
    const int level = qBound(0, options.compressionLevel, 9);
    args << QStringLiteral("-mx=%1").arg(level);
    args << QStringLiteral("--") << options.archivePath
         << sourceInfo.absoluteFilePath();

    LOG_DEBUG("StreamBackend", "Compress: %s",
              ProcessRunner::maskedCommand(sevenZip, args).toUtf8().constData());

    emit progressChanged(0, 100, 0, -1);
    const ProcessResult result = ProcessRunner::run(
        sevenZip, args, QString(), QProcessEnvironment(),
        QString(), 0, &m_cancelRequested,
        [this](const QString &line, bool isError) {
            if (!isError && !line.isEmpty()) {
                emit outputReady(line);
                emit progressChanged(50, 100, 50, -1);
            }
        });

    if (result.cancelled) {
        emit errorOccurred(ArchiveErrorCode::Cancelled,
                           tr("Operation cancelled"));
        return;
    }
    if (!result.started) {
        emit errorOccurred(ArchiveErrorCode::ToolNotFound,
                           tr("Failed to start 7z"));
        return;
    }
    if (!result.success()) {
        emit errorOccurred(
            ArchiveErrorCode::Unknown,
            tr("Compression failed: %1").arg(result.stdErr.trimmed()));
        return;
    }
    if (!QFileInfo::exists(options.archivePath)) {
        emit errorOccurred(ArchiveErrorCode::Unknown,
                           tr("Compression did not produce an output file"));
        return;
    }

    emit progressChanged(100, 100, 100, -1);
    emit operationFinished(true, tr("Compression completed"));
}

void StreamBackend::addFiles(const AddFilesOptions &)
{
    emit errorOccurred(ArchiveErrorCode::OperationNotSupported,
                       tr("Cannot add files to a pure compression stream"));
}

void StreamBackend::deleteFiles(const DeleteFilesOptions &)
{
    emit errorOccurred(ArchiveErrorCode::OperationNotSupported,
                       tr("Cannot delete files from a pure compression stream"));
}

void StreamBackend::renameEntry(const RenameEntryOptions &)
{
    emit errorOccurred(ArchiveErrorCode::OperationNotSupported,
                       tr("Cannot rename entries in a pure compression stream"));
}

void StreamBackend::testArchive(const TestOptions &)
{
    if (m_format == ArchiveFormat::Zstd) {
        const auto cancel = [this]() { return isCancelled(); };
        const auto progress = [this](qint64 done, qint64 total) {
            const int percent = total > 0
                ? qBound(0, static_cast<int>(done * 100 / total), 100)
                : 0;
            emit progressChanged(percent, 100, percent, -1);
        };
        QString errorText;
        const ZstdCodec::Result result = ZstdCodec::verifyFile(
            m_archivePath, cancel, progress, &errorText);
        if (result == ZstdCodec::Result::Cancelled) {
            emit errorOccurred(ArchiveErrorCode::Cancelled, tr("Operation cancelled"));
            return;
        }
        if (result == ZstdCodec::Result::Error) {
            emit errorOccurred(ArchiveErrorCode::CorruptedArchive,
                               errorText.isEmpty()
                                   ? tr("Stream test failed")
                                   : errorText);
            return;
        }
        emit operationFinished(true, tr("Stream integrity verified"));
        return;
    }

    const QString sevenZip = sevenZipPath();
    if (sevenZip.isEmpty()) {
        emit errorOccurred(ArchiveErrorCode::ToolNotFound, tr("7z tool not found"));
        return;
    }

    const ProcessResult result = ProcessRunner::run(
        sevenZip,
        {QStringLiteral("t"), QStringLiteral("-sccUTF-8"),
         QStringLiteral("--"), m_archivePath},
        QString(), QProcessEnvironment(), QString(),
        300000, &m_cancelRequested);

    if (result.cancelled) {
        emit errorOccurred(ArchiveErrorCode::Cancelled, tr("Operation cancelled"));
        return;
    }
    if (!result.success()) {
        emit errorOccurred(ArchiveErrorCode::CorruptedArchive,
                           tr("Stream test failed"));
        return;
    }
    emit operationFinished(true, tr("Stream integrity verified"));
}

void StreamBackend::closeArchive()
{
    m_isOpen = false;
    m_archivePath.clear();
    m_entry = ArchiveEntry();
}
