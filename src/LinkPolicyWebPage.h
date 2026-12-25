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

    // Scrolls to a section, or to the top when the anchor is empty.
    void goToSection(const QString &anchor);
    // Shows a short message over the document that goes away by itself.
    void showNotice(const QString &message);

signals:
    // A clicked link points at a local file or folder, which may not exist. The
    // URL keeps its fragment, if any.
    void fileLinkClicked(const QUrl &url);

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType navigationType, bool isMainFrame) override;

private:
    void callLinksScript(const QString &function, const QString &argument);

    LinkPolicy linkPolicy;
};
