// QArchiver / 小Q解压
// Regression tests for the modern layout's system-places sidebar.
// 现代布局系统位置侧栏的回归测试。

#include <QApplication>
#include <QDir>
#include <QLabel>
#include <QSet>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QtTest>

#include "ui/widgets/ArchiveFolderPane.h"

class TestFolderPane : public QObject {
    Q_OBJECT

private slots:
    void localPlacesDoNotRepeatPaths();
    void subdirectoryKeepsAncestorSelected();
    void outsideHomeSelectsFileSystemPlace();
    void archiveSummaryUsesStructuredLeftAlignedRows();
};

namespace {
QTreeWidget *placesTree(ArchiveFolderPane &pane)
{
    pane.setLocalMode(true);
    return pane.findChild<QTreeWidget *>();
}

QString itemPath(const QTreeWidgetItem *item)
{
    return item ? item->data(0, Qt::UserRole).toString() : QString();
}

QTreeWidgetItem *findPath(QTreeWidget *tree, const QString &path)
{
    const QString wanted = QDir::cleanPath(path);
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = tree->topLevelItem(i);
        if (QDir::cleanPath(itemPath(item)) == wanted) {
            return item;
        }
    }
    return nullptr;
}
} // namespace

void TestFolderPane::localPlacesDoNotRepeatPaths()
{
    ArchiveFolderPane pane;
    QTreeWidget *tree = placesTree(pane);
    QVERIFY(tree);
    QVERIFY(tree->topLevelItemCount() > 0);

    QSet<QString> seen;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        const QString path = itemPath(tree->topLevelItem(i));
        QVERIFY2(!path.isEmpty(), "every place must carry an absolute path");
        QVERIFY2(!seen.contains(path),
                 qPrintable(QStringLiteral("duplicate place path: %1").arg(path)));
        seen.insert(path);
    }
}

void TestFolderPane::subdirectoryKeepsAncestorSelected()
{
    ArchiveFolderPane pane;
    QTreeWidget *tree = placesTree(pane);
    QVERIFY(tree);

    QTreeWidgetItem *home = findPath(tree, QDir::homePath());
    QVERIFY2(home, "the Home place should always be available");

    pane.setCurrentLocalPath(
        QDir::home().filePath(QStringLiteral("some/sub/directory")));
    QCOMPARE(tree->currentItem(), home);

    // Selecting another place and then entering a directory below Home must
    // move the highlight back instead of keeping the stale previous place.
    // 选中另一个位置后再进入 Home 下的目录，必须切回 Home，而不是残留旧高亮。
    QTreeWidgetItem *rootPlace = findPath(tree, QDir::rootPath());
    QVERIFY(rootPlace);
    pane.setCurrentLocalPath(QDir::rootPath());
    QCOMPARE(tree->currentItem(), rootPlace);

    pane.setCurrentLocalPath(QDir::home().filePath(QStringLiteral("Documents")));
    QCOMPARE(tree->currentItem(), home);
}

void TestFolderPane::outsideHomeSelectsFileSystemPlace()
{
    ArchiveFolderPane pane;
    QTreeWidget *tree = placesTree(pane);
    QVERIFY(tree);

    QTreeWidgetItem *rootPlace = findPath(tree, QDir::rootPath());
    QVERIFY(rootPlace);

    const QString outside =
        QDir(QDir::rootPath())
            .filePath(QStringLiteral("qarchiver-test-outside-home"));
    pane.setCurrentLocalPath(outside);
    QCOMPARE(tree->currentItem(), rootPlace);
}

void TestFolderPane::archiveSummaryUsesStructuredLeftAlignedRows()
{
    ArchiveFolderPane pane;
    ArchiveStats stats;
    stats.archivePath = QStringLiteral("/tmp/example.zip");
    stats.format = ArchiveFormat::Zip;
    stats.archiveSize = 1234;
    stats.fileCount = 2;
    stats.folderCount = 1;
    stats.unpackedSize = 4096;
    stats.modified = QDateTime::currentDateTime();
    stats.canModify = true;
    stats.backendName = QStringLiteral("TestBackend");

    pane.setArchiveInfo(stats);
    pane.setSelection({});

    auto *stack = pane.findChild<QStackedWidget *>();
    QVERIFY(stack);
    QCOMPARE(stack->currentIndex(), 0);

    auto *name = pane.findChild<QLabel *>(QStringLiteral("ModernDetailsName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("example.zip"));
    QVERIFY(!(name->alignment() & Qt::AlignHCenter));

    const QList<QLabel *> values =
        pane.findChildren<QLabel *>(QStringLiteral("ModernDetailsValue"));
    QVERIFY(!values.isEmpty());
    bool sawContents = false;
    for (QLabel *value : values) {
        QVERIFY(!(value->alignment() & Qt::AlignHCenter));
        QVERIFY2(!value->text().contains(QLatin1Char('\n')),
                 "detail values must be single fields, not multiline blobs");
        if (value->text().contains(QStringLiteral("2 files"))
            || value->text().contains(QStringLiteral("2 个文件"))) {
            sawContents = true;
        }
    }
    QVERIFY(sawContents);

    pane.clear();
    QCOMPARE(stack->currentIndex(), 0);
    QVERIFY(name->text() != QStringLiteral("example.zip"));
}

QTEST_MAIN(TestFolderPane)
#include "tst_folderpane.moc"
