#include "MainWindow.h"
#include "ResourceSchemeHandler.h"
#include "Version.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDirIterator>
#include <QFileInfo>
#include <QFontDatabase>
#include <QIcon>
#include <QStringList>
#include <QTextStream>
#include <QTimer>

namespace
{
void registerBundledFonts()
{
    QDirIterator fontIterator(QStringLiteral(":/fonts"), {QStringLiteral("*.ttf")});
    while (fontIterator.hasNext()) {
        QFontDatabase::addApplicationFont(fontIterator.next());
    }
}
}

int main(int argc, char *argv[])
{
    ResourceSchemeHandler::registerScheme();

    QApplication app(argc, argv);
    registerBundledFonts();
    ResourceSchemeHandler::install();
    QApplication::setApplicationName(QStringLiteral("madqt"));
    QApplication::setApplicationDisplayName(QStringLiteral("madqt"));
    QApplication::setOrganizationName(QStringLiteral("madqt"));
    QApplication::setWindowIcon(
        QIcon::fromTheme(QStringLiteral("org.xeyes.madqt"), QIcon(QStringLiteral(":/icons/madqt.svg"))));
    QApplication::setDesktopFileName(QStringLiteral("org.xeyes.madqt"));
    QApplication::setApplicationVersion(QStringLiteral(MADQT_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("A simple markdown viewer built with Qt Widgets."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Markdown file to open."));
    const QCommandLineOption checkImagesOption(QStringLiteral("check-images"),
        QStringLiteral("Render the file, print the base URL and whether each image loaded, then exit."));
    parser.addOption(checkImagesOption);
    parser.process(app);

    const QStringList positionalArguments = parser.positionalArguments();
    const bool checkImages = parser.isSet(checkImagesOption);
    if (checkImages) {
        if (positionalArguments.isEmpty()) {
            QTextStream(stderr) << "--check-images requires a file\n";
            return 2;
        }
        const QFileInfo input(positionalArguments.constFirst());
        if (!input.isFile() || !input.isReadable()) {
            QTextStream(stderr) << "cannot read " << input.absoluteFilePath() << '\n';
            return 3;
        }
    }

    MainWindow window;
    window.show();

    if (checkImages) {
        window.reportImagesAfterNextLoad(
            [](bool pageLoaded, const QUrl &baseUrl, const QList<MainWindow::ImageStatus> &images) {
                QTextStream out(stdout);
                out << "base " << baseUrl.toString() << '\n';
                for (const MainWindow::ImageStatus &image : images) {
                    out << "image " << (image.loaded ? "ok " : "missing ") << image.source << ' '
                        << image.resolvedUrl << '\n';
                }
                out.flush();
                QCoreApplication::exit(pageLoaded ? 0 : 3);
            });
        QTimer::singleShot(60000, [] {
            QTextStream(stderr) << "timed out waiting for the page to load\n";
            QCoreApplication::exit(4);
        });
    }

    if (!positionalArguments.isEmpty()) {
        const QString requestedPath = QFileInfo(positionalArguments.constFirst()).absoluteFilePath();
        if (checkImages) {
            if (!window.loadMarkdownFile(requestedPath, MainWindow::LoadMode::Diagnostic)) {
                QTextStream(stderr) << "cannot read " << requestedPath << '\n';
                return 3;
            }
        } else {
            window.loadMarkdownFile(requestedPath);
        }
    }

    return app.exec();
}
