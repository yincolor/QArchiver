// QArchiver / 小Q解压
// Headless CLI archive operations built on the same backends as the GUI.
// 基于与界面相同后端的无界面 CLI 压缩包操作。

#include "app/CommandLineRunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>

#include "backends/ArchiveBackend.h"
#include "common/FormatRegistry.h"
#include "core/ArchiveBackendFactory.h"
#include "utils/FileUtils.h"
#include "utils/MimeTypeHelper.h"

namespace {

constexpr ArchiveErrorCode kRetryableCodes[] = {
    ArchiveErrorCode::UnsupportedFormat,
    ArchiveErrorCode::EncodingError,
    ArchiveErrorCode::CorruptedArchive,
    ArchiveErrorCode::Unknown
};

bool isRetryable(ArchiveErrorCode code)
{
    for (ArchiveErrorCode candidate : kRetryableCodes) {
        if (candidate == code) {
            return true;
        }
    }
    return false;
}

struct BackendState {
    bool finished = false;
    bool success = false;
    bool passwordRequested = false;
    bool listed = false;
    ArchiveErrorCode code = ArchiveErrorCode::Unknown;
    QString message;
    QList<ArchiveEntry> entries;
};

void wireSignals(ArchiveBackend *backend, BackendState *state)
{
    QObject::connect(backend, &ArchiveBackend::fileListReady, backend,
                     [state](const QList<ArchiveEntry> &entries) {
                         state->entries = entries;
                         state->listed = true;
                         state->success = true;
                         state->finished = true;
                     });
    QObject::connect(backend, &ArchiveBackend::operationFinished, backend,
                     [state](bool ok, const QString &message) {
                         state->finished = true;
                         state->success = ok;
                         state->message = message;
                         if (!ok) {
                             state->code = ArchiveErrorCode::Unknown;
                         }
                     });
    QObject::connect(backend, &ArchiveBackend::errorOccurred, backend,
                     [state](ArchiveErrorCode code, const QString &message) {
                         state->finished = true;
                         state->success = false;
                         state->code = code;
                         state->message = message;
                     });
    QObject::connect(backend, &ArchiveBackend::passwordRequested, backend,
                     [state]() { state->passwordRequested = true; });
}

BackendState newState()
{
    BackendState state;
    state.code = ArchiveErrorCode::Unknown;
    return state;
}

// Run one backend attempt with open + optional list + action.
template <typename Action>
BackendState runAttempt(ArchiveFormat format, const QString &archivePath,
                        bool readPolicy, const QString &password,
                        Action action)
{
    std::unique_ptr<ArchiveBackend> backend(readPolicy
        ? ArchiveBackendFactory::createForRead(format, archivePath)
        : ArchiveBackendFactory::create(format));
    BackendState state = newState();
    if (!backend) {
        state.message = QStringLiteral("No backend available for %1")
                            .arg(formatToString(format));
        state.finished = true;
        return state;
    }
    wireSignals(backend.get(), &state);
    backend->openArchive(archivePath);
    if (state.passwordRequested || (!state.success && state.finished)) {
        return state;
    }
    // openArchive does not emit operationFinished on success, so reset a
    // possibly stale failure state before the real action.
    state.finished = false;
    state.success = false;
    state.code = ArchiveErrorCode::Unknown;
    return action(backend.get(), &state);
}

template <typename Action>
BackendState runWithFallback(ArchiveFormat format, const QString &archivePath,
                             const QString &password, Action action)
{
    const bool viaLibArchive =
        ArchiveBackendFactory::usesLibArchiveForRead(format, archivePath);
    BackendState state = runAttempt(format, archivePath, true, password, action);
    if (viaLibArchive && !state.success && !state.passwordRequested
        && isRetryable(state.code)) {
        state = runAttempt(format, archivePath, false, password, action);
    }
    return state;
}

bool reportFailure(const BackendState &state, const QString &action)
{
    QTextStream err(stderr);
    if (state.passwordRequested) {
        err << action << QStringLiteral(" failed: password required "
                                       "(use --password)\n");
    } else if (!state.message.isEmpty()) {
        err << action << QStringLiteral(" failed: ") << state.message << '\n';
    } else {
        err << action << QStringLiteral(" failed\n");
    }
    return false;
}

bool runList(const QString &archivePath, const QString &password)
{
    const ArchiveFormat format = MimeTypeHelper::detect(archivePath);
    if (format == ArchiveFormat::Unknown) {
        QTextStream(stderr) << QStringLiteral("Unrecognized archive format: ")
                            << archivePath << '\n';
        return false;
    }
    const BackendState state = runWithFallback(
        format, archivePath, password,
        [password](ArchiveBackend *backend, BackendState *out) {
            ListOptions options;
            options.password = password;
            backend->listContents(options);
            return *out;
        });
    if (!state.listed || !state.success) {
        if (state.passwordRequested) {
            QTextStream(stderr)
                << QStringLiteral("list failed: password required "
                                  "(use --password)\n");
        } else if (!state.message.isEmpty()) {
            QTextStream(stderr) << QStringLiteral("list failed: ")
                                << state.message << '\n';
        } else {
            QTextStream(stderr) << QStringLiteral("list failed\n");
        }
        return false;
    }
    QTextStream out(stdout);
    for (const ArchiveEntry &entry : state.entries) {
        out << entry.path << '\n';
    }
    return true;
}

bool runTest(const QString &archivePath, const QString &password)
{
    const ArchiveFormat format = MimeTypeHelper::detect(archivePath);
    if (format == ArchiveFormat::Unknown) {
        QTextStream(stderr) << QStringLiteral("Unrecognized archive format: ")
                            << archivePath << '\n';
        return false;
    }
    const BackendState state = runWithFallback(
        format, archivePath, password,
        [password](ArchiveBackend *backend, BackendState *out) {
            TestOptions options;
            options.password = password;
            backend->testArchive(options);
            return *out;
        });
    if (!state.success) {
        return reportFailure(state, QStringLiteral("test"));
    }
    QTextStream(stdout) << QStringLiteral("Archive integrity verified\n");
    return true;
}

bool runExtract(const QString &archivePath, const QString &dest,
                const QString &password)
{
    const ArchiveFormat format = MimeTypeHelper::detect(archivePath);
    if (format == ArchiveFormat::Unknown) {
        QTextStream(stderr) << QStringLiteral("Unrecognized archive format: ")
                            << archivePath << '\n';
        return false;
    }
    QString destination = dest;
    if (destination.isEmpty()) {
        const QFileInfo info(archivePath);
        const QString base = FormatRegistry::stripArchiveExtension(
            info.fileName());
        destination = QDir(info.absolutePath()).filePath(
            base.isEmpty() ? QStringLiteral("extracted") : base);
        if (QFileInfo::exists(destination)
            || QFileInfo(destination).isSymLink()) {
            destination = FileUtils::uniqueDestinationPath(destination);
        }
    } else {
        destination = QFileInfo(destination).absoluteFilePath();
    }
    if (!QDir().mkpath(destination)) {
        QTextStream(stderr) << QStringLiteral("Cannot create destination: ")
                            << destination << '\n';
        return false;
    }

    const BackendState state = runWithFallback(
        format, archivePath, password,
        [destination, password](ArchiveBackend *backend,
                                BackendState *out) {
            // Populate entries first; some backends use the list for selected
            // extraction and progress totals.
            ListOptions listOptions;
            listOptions.password = password;
            backend->listContents(listOptions);
            if (out->passwordRequested || !out->success) {
                return *out;
            }
            out->finished = false;
            out->success = false;
            out->code = ArchiveErrorCode::Unknown;
            ExtractOptions options;
            options.destDir = destination;
            options.preservePaths = true;
            options.overwrite = OverwritePolicy::Always;
            options.password = password;
            backend->extract(options);
            return *out;
        });
    if (!state.success) {
        return reportFailure(state, QStringLiteral("extract"));
    }
    QTextStream(stdout) << destination << '\n';
    return true;
}

bool runAdd(const QString &archivePath, const QStringList &sources,
            const QString &password)
{
    if (sources.isEmpty()) {
        QTextStream(stderr) << QStringLiteral("No files specified to add\n");
        return false;
    }
    const ArchiveFormat format = MimeTypeHelper::detect(archivePath);
    if (format == ArchiveFormat::Unknown) {
        QTextStream(stderr) << QStringLiteral("Unrecognized archive format: ")
                            << archivePath << '\n';
        return false;
    }
    if (isReadOnlyFormat(format)) {
        QTextStream(stderr) << QStringLiteral("The %1 format is read-only\n")
                                   .arg(formatToString(format));
        return false;
    }
    BackendState state = newState();
    std::unique_ptr<ArchiveBackend> backend(
        ArchiveBackendFactory::create(format));
    if (!backend) {
        QTextStream(stderr) << QStringLiteral("No backend available for ")
                            << formatToString(format) << '\n';
        return false;
    }
    wireSignals(backend.get(), &state);
    backend->openArchive(archivePath);
    if (!state.finished && !state.passwordRequested) {
        AddFilesOptions options;
        options.archivePath = QFileInfo(archivePath).absoluteFilePath();
        options.sourceFiles = sources;
        options.password = password;
        backend->addFiles(options);
    }
    if (!state.success) {
        return reportFailure(state, QStringLiteral("add"));
    }
    QTextStream(stdout) << archivePath << '\n';
    return true;
}

} // namespace

namespace CommandLineRunner {

int run(const CommandLine::Options &options)
{
    bool ok = false;
    switch (options.cliAction) {
    case CommandLine::CliAction::List:
        ok = runList(options.cliArchive, options.password);
        break;
    case CommandLine::CliAction::Extract:
        ok = runExtract(options.cliArchive, options.extractDest,
                        options.password);
        break;
    case CommandLine::CliAction::Test:
        ok = runTest(options.cliArchive, options.password);
        break;
    case CommandLine::CliAction::Add:
        ok = runAdd(options.cliArchive, options.archives, options.password);
        break;
    case CommandLine::CliAction::None:
        ok = true;
        break;
    }
    return ok ? 0 : 1;
}

} // namespace CommandLineRunner
