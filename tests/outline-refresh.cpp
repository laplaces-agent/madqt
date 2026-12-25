// Regression check: the outline (table of contents) follows the document while
// it is open, both when another file is opened and when the file is reloaded.

#include "MainWindow.h"
#include "ResourceSchemeHandler.h"
#include "TocPanel.h"

#include <QAction>
#include <QApplication>
#include <QFile>
#include <QLineEdit>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QWebEngineView>

#include <memory>

namespace
{
constexpr int kTimeoutMs = 10000;

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}
}

class OutlineRefreshTest final : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QVERIFY(directory.isValid());
        first = directory.filePath(QStringLiteral("first.md"));
        second = directory.filePath(QStringLiteral("second.md"));
        QVERIFY(writeFile(first, "# Alpha\n\n## Beta\n"));
        QVERIFY(writeFile(second, "# Gamma\n\n## Delta\n\n## Epsilon\n"));

        window = std::make_unique<MainWindow>();
        window->show();
        panel = window->findChild<TocPanel *>();
        QVERIFY(panel);
        tree = panel->findChild<QTreeWidget *>();
        filter = panel->findChild<QLineEdit *>();
        QVERIFY(tree && filter);

        auto *viewer = window->findChild<QWebEngineView *>();
        QVERIFY(viewer);
        QSignalSpy loaded(viewer, &QWebEngineView::loadFinished);
        QVERIFY(window->loadMarkdownFile(first));
        QTRY_VERIFY_WITH_TIMEOUT(!loaded.isEmpty(), kTimeoutMs);
        toggle = nullptr;
        for (QAction *action : window->actions()) {
            if (action->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_T)) {
                toggle = action;
            }
        }
        QVERIFY(toggle);
        toggle->setChecked(true);
        QVERIFY(panel->isVisible());
        // Wait for the first document's own headings, so each test starts from a
        // settled outline.
        QTRY_COMPARE_WITH_TIMEOUT(visibleHeadings(), QStringList({"Alpha", "Beta"}), kTimeoutMs);
    }

    void cleanup() { window.reset(); }

    void openingAnotherDocument()
    {
        QVERIFY(window->loadMarkdownFile(second));
        QTRY_COMPARE_WITH_TIMEOUT(
            visibleHeadings(), QStringList({"Gamma", "Delta", "Epsilon"}), kTimeoutMs);
    }

    void openingAnotherDocumentClearsFilter()
    {
        filter->setText(QStringLiteral("beta"));
        QVERIFY(window->loadMarkdownFile(second));
        QTRY_COMPARE_WITH_TIMEOUT(
            visibleHeadings(), QStringList({"Gamma", "Delta", "Epsilon"}), kTimeoutMs);
        QVERIFY(filter->text().isEmpty());
    }

    void reloadingKeepsFilter()
    {
        filter->setText(QStringLiteral("bet"));
        QCOMPARE(visibleHeadings(), QStringList({"Alpha", "Beta"}));
        QVERIFY(writeFile(first, "# Alpha\n\n## Better\n\n## Zeta\n"));
        QTRY_COMPARE_WITH_TIMEOUT(visibleHeadings(), QStringList({"Alpha", "Better"}), kTimeoutMs);
        QCOMPARE(filter->text(), QStringLiteral("bet"));
    }

    void reopeningResetsOutline()
    {
        tree->topLevelItem(0)->setExpanded(false);
        tree->setCurrentItem(tree->topLevelItem(0));
        toggle->setChecked(false);
        toggle->setChecked(true);
        QTRY_COMPARE_WITH_TIMEOUT(visibleHeadings(), QStringList({"Alpha", "Beta"}), kTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(tree->topLevelItem(0)->isExpanded(), kTimeoutMs);
        QVERIFY(!tree->currentItem());
    }

private:
    QStringList visibleHeadings() const
    {
        QStringList headings;
        for (QTreeWidgetItemIterator it(tree, QTreeWidgetItemIterator::NotHidden); *it; ++it) {
            headings.append((*it)->text(0));
        }
        return headings;
    }

    QTemporaryDir directory;
    QString first;
    QString second;
    std::unique_ptr<MainWindow> window;
    TocPanel *panel {};
    QTreeWidget *tree {};
    QLineEdit *filter {};
    QAction *toggle {};
};

int main(int argc, char *argv[])
{
    ResourceSchemeHandler::registerScheme();
    QApplication app(argc, argv);
    ResourceSchemeHandler::install();
    OutlineRefreshTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "outline-refresh.moc"
