#ifndef QARCHIVER_APP_COMMANDLINERUNNER_H
#define QARCHIVER_APP_COMMANDLINERUNNER_H

// QArchiver / 小Q解压
// Synchronous headless implementations for --list/--extract/--test/--add.
// --list/--extract/--test/--add 的同步无界面实现。

#include "app/CommandLine.h"

namespace CommandLineRunner {

// Runs the selected headless action.  Returns the process exit code.
// 执行选定的无界面操作，返回进程退出码。
int run(const CommandLine::Options &options);

} // namespace CommandLineRunner

#endif // QARCHIVER_APP_COMMANDLINERUNNER_H
