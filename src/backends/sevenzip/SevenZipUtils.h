#ifndef SEVENZIPUTILS_H
#define SEVENZIPUTILS_H

// QArchiver / 小Q解压
// Shared 7-Zip path, listfile and legacy-encoding helpers.
// 共用的 7-Zip 路径、列表文件与旧编码辅助函数。

#include <QByteArray>
#include <QString>
#include <QStringList>

// Helpers shared by the 7-Zip based backends (7z/zip, tar, rar).
namespace SevenZipUtils {

// A plain, uniquely named listfile that removes itself on destruction.
// A QTemporaryFile cannot be used here: on Windows 7-Zip fails to open a
// listfile created by QTemporaryFile even after it was closed, reporting
// "the file is being used by another process".  Plain QFile files work.
// 自行管理的唯一命名列表文件，析构时删除。
// 不能使用 QTemporaryFile：Windows 上即使已关闭，7-Zip 打开它时仍会报
// “另一个程序正在使用此文件”；普通 QFile 创建的文件正常。
class ListFile {
public:
    explicit ListFile(const QString &tag = QStringLiteral("list"));
    ~ListFile();
    ListFile(const ListFile &) = delete;
    ListFile &operator=(const ListFile &) = delete;

    // Write the payload, close the file and wait until it is readable.
    // 写入内容、关闭文件，并等待其可读。
    bool write(const QByteArray &payload);
    QString path() const { return m_path; }

private:
    QString m_path;
};

// Resolve the validated 7-Zip executable: QARCHIVER_7Z_PATH override,
// program-relative helper, then a system PATH fallback.
// 解析经过校验的 7-Zip 可执行文件：QARCHIVER_7Z_PATH 覆盖值、
// 程序相关目录中的辅助程序，最后回退系统 PATH。
QString resolveSevenZip();

// Write @p entries to a UTF-8 or legacy-codepage listfile and append the
// matching -scs/-i@ switches to @p args.  A temporary file keeps the command
// line free of wildcard/leading-dash/@-listfile surprises.
// 将 @p entries 写入 UTF-8 或旧代码页列表文件，并向 @p args 追加
// 对应的 -scs/-i@ 开关。使用临时文件可避免通配符、前导短横线
// 和 @ 列表文件被命令行误解析。
bool appendListFileArgs(ListFile &file, const QStringList &entries,
                        const QString &encoding, QStringList &args);

// Collect the raw bytes of the "Path = ..." lines from `7z l -slt` output.
//
// The whole stdout also contains the 7-Zip banner, sizes, timestamps and the
// archive's own path; sampling those bytes makes the encoding vote flip on
// archives with a single non-UTF-8 member.  Only member names are relevant.
// 从 `7z l -slt` 输出中收集 "Path = ..." 行的原始字节。
// 整个 stdout 还包含 7-Zip 的横幅、大小、时间戳以及压缩包自身路径，
// 把这些字节也拿来投票，会让只含一个非 UTF-8 成员的压缩包判错。
// 只有成员名才是相关的。
QByteArray sampleNameBytes(const QByteArray &rawOutput);

// Best-effort free-space check before 7-Zip rewrites an archive to a temporary
// file in the same directory.  The original archive stays untouched until the
// temporary file is complete.
// 7-Zip 在同目录写临时文件重写压缩包前做一次尽力而为的可用空间检查；
// 临时文件完成前原压缩包保持不变。
bool checkRewriteSpace(const QString &archivePath);

// Remove 7-Zip's <archive>.tmp when the operation failed or was cancelled and
// the temporary file did not exist before the operation started.
// 操作失败或取消时，如果操作前不存在 <archive>.tmp，则清理遗留的临时文件。
void cleanupTempArchive(const QString &archivePath, bool existedBefore);
bool tempArchiveExists(const QString &archivePath);

// 7-Zip on Linux writes legacy-codepage member names as raw bytes, so the
// extracted tree can contain GBK/Big5/... filenames.  Rename them to UTF-8
// bottom-up (children first, then the directory itself).  Windows is a no-op:
// 7z.exe already creates Unicode filenames.
// Linux 上的 7-Zip 会以原始字节写出旧代码页成员名，因此解压目录中可能出现
// GBK/Big5 等文件名。这里自底向上（先子项、后目录本身）重命名为 UTF-8。
// Windows 上不做处理：7z.exe 已创建 Unicode 文件名。
void renameLegacyExtractedTree(const QByteArray &dirBytes, const QString &encoding);

} // namespace SevenZipUtils

#endif // SEVENZIPUTILS_H
