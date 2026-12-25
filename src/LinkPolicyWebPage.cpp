#include "LinkPolicyWebPage.h"

#include <QDesktopServices>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

LinkPolicyWebPage::LinkPolicyWebPage(LinkPolicy linkPolicy, QObject *parent)
    : QWebEnginePage(parent)
    , linkPolicy(linkPolicy)
{
    if (linkPolicy == LinkPolicy::IgnoreClicks) {
        return;
    }

    QFile source(QStringLiteral(":/scripts/links.js"));
    if (!source.open(QIODevice::ReadOnly)) {
        qWarning("cannot read the bundled links.js");
        return;
    }
    QWebEngineScript script;
    script.setName(QStringLiteral("madqt-links"));
    script.setSourceCode(QString::fromUtf8(source.readAll()));
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setWorldId(QWebEngineScript::ApplicationWorld);
    scripts().insert(script);
}

void LinkPolicyWebPage::goToSection(const QString &anchor)
{
    callLinksScript(QStringLiteral("goTo"), anchor);
}

void LinkPolicyWebPage::showNotice(const QString &message)
{
    callLinksScript(QStringLiteral("notify"), message);
}

void LinkPolicyWebPage::callLinksScript(const QString &function, const QString &argument)
{
    // JSON gives a safely quoted string; the script spreads the array.
    const QString arguments = QString::fromUtf8(
        QJsonDocument(QJsonArray {argument}).toJson(QJsonDocument::Compact));
    runJavaScript(QStringLiteral("window.madqtLinks.%1(...%2);").arg(function, arguments),
        QWebEngineScript::ApplicationWorld);
}

bool LinkPolicyWebPage::acceptNavigationRequest(const QUrl &url, NavigationType navigationType, bool isMainFrame)
{
    if (navigationType != NavigationTypeLinkClicked) {
        return QWebEnginePage::acceptNavigationRequest(url, navigationType, isMainFrame);
    }

    if (linkPolicy == LinkPolicy::IgnoreClicks) {
        return false;
    }

    if (url.isLocalFile()) {
        emit fileLinkClicked(url);
        return false;
    }

    QDesktopServices::openUrl(url);
    return false;
}
