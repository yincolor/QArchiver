#ifndef QARCHIVER_APP_COMMANDLINE_H
#define QARCHIVER_APP_COMMANDLINE_H

// QArchiver / 小Q解压
// Command line parsing for the application entry point.
// 应用入口的命令行解析。

#include <QString>
#include <QStringList>

class QCoreApplication;

namespace CommandLine {

// Parsed command line options.
// 解析后的命令行选项。
enum class CliAction {
    None,
    List,
    Extract,
    Test,
    Add
};

struct Options {
    // Headless command-line action. / 无界面命令行操作。
    CliAction cliAction = CliAction::None;
    // Archive targeted by --list/--extract/--test/--add.
    // --list/--extract/--test/--add 指定的压缩包。
    QString cliArchive;
    // --extract-to destination directory. / --extract-to 目标目录。
    QString extractDest;
    // --password value for headless operations. / 无界面操作的密码。
    QString password;
    // Positional arguments (archive to open or extract). / 位置参数（要打开或解压的压缩包）。
    QStringList archives;
    // --lang value, empty when the option was not given. / --lang 的值，未指定时为空。
    QString language;
    // --oneclick: extract instead of opening. / --oneclick：直接解压而不打开。
    bool oneClick = false;
    // --compress <format>: create an archive without the compress dialog.
    // --compress <格式>：不打开压缩对话框直接创建压缩包。
    QString compressFormat;
    // --output <path>: target archive for --compress. / --output <路径>：压缩目标。
    QString compressOutput;
    // --compress-dialog: open the compress dialog for the given paths.
    // --compress-dialog：为指定路径打开压缩对话框。
    bool compressDialog = false;
    // --open-after: after --compress / --compress-dialog succeeds, open the
    // created archive in the main window (Explorer context menu).
    // --open-after：压缩成功后用主窗口打开生成的压缩包（资源管理器右键菜单）。
    bool openAfterCompress = false;
    // --register-associations / --unregister-associations: update the current
    // user's archive associations and exit (installer/uninstaller helper).
    // --register-associations / --unregister-associations：更新当前用户的
    // 压缩包格式关联后退出（安装器/卸载器辅助）。
    bool registerAssociations = false;
    bool unregisterAssociations = false;
    // --preferences: open the preferences dialog on startup. / --preferences：启动时打开偏好设置。
    bool preferences = false;
    // --benchmark: open the 7-Zip benchmark dialog on startup. / --benchmark：启动时打开 7-Zip 测试对话框。
    bool benchmark = false;
};

// Parse argv/argc of an already constructed application object.  The parser
// also handles --help/--version and may exit the process.
// 解析已构造的应用对象的命令行参数；同时处理 --help/--version，可能直接退出进程。
Options parse(QCoreApplication &app);

} // namespace CommandLine

#endif // QARCHIVER_APP_COMMANDLINE_H
