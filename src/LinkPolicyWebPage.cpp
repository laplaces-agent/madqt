#include "LinkPolicyWebPage.h"

#include <QDesktopServices>
#include <QFileInfo>

namespace
{
bool isLocalMarkdownLink(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return false;
    }

    // Same suffixes as the open dialog's filter in MainWindow.
    static const QStringList suffixes {
        QStringLiteral("md"),
        QStringLiteral("markdown"),
        QStringLiteral("mdown"),
        QStringLiteral("mkd"),
        QStringLiteral("mkdn"),
    };
    const QFileInfo fileInfo(url.toLocalFile());
    return suffixes.contains(fileInfo.suffix(), Qt::CaseInsensitive) && !fileInfo.isDir();
}
}

LinkPolicyWebPage::LinkPolicyWebPage(LinkPolicy linkPolicy, QObject *parent)
    : QWebEnginePage(parent)
    , linkPolicy(linkPolicy)
{
}

bool LinkPolicyWebPage::acceptNavigationRequest(const QUrl &url, NavigationType navigationType, bool isMainFrame)
{
    if (navigationType != NavigationTypeLinkClicked) {
        return QWebEnginePage::acceptNavigationRequest(url, navigationType, isMainFrame);
    }

    if (linkPolicy == LinkPolicy::IgnoreClicks) {
        return false;
    }

    // Anchor links within the current document still scroll in place.
    if (url.hasFragment() && url.matches(this->url(), QUrl::RemoveFragment)) {
        return true;
    }

    if (isLocalMarkdownLink(url)) {
        emit markdownLinkClicked(url);
        return false;
    }

    QDesktopServices::openUrl(url);
    return false;
}
