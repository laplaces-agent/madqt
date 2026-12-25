#pragma once

#include <QWebEnginePage>

enum class LinkPolicy
{
    OpenExternally,
    IgnoreClicks,
};

class LinkPolicyWebPage final : public QWebEnginePage
{
    Q_OBJECT

public:
    explicit LinkPolicyWebPage(LinkPolicy linkPolicy, QObject *parent = nullptr);

signals:
    // A clicked link points at a local markdown file (which may not exist). The
    // URL keeps its fragment, if any.
    void markdownLinkClicked(const QUrl &url);

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType navigationType, bool isMainFrame) override;

private:
    LinkPolicy linkPolicy;
};
