#pragma once

#include <QWidget>

class QLabel;
class QPushButton;
class QTextBrowser;
class QToolButton;

/// Read-only detail page used instead of modal dialogs.  The page has a
/// back action, a heading, an optional subtitle, a copy action and a rich
/// text body with a readable line length.
class ReaderDetailPage : public QWidget {
    Q_OBJECT
public:
    explicit ReaderDetailPage(QWidget *parent = nullptr);

    void setBackText(const QString &text);
    void setContent(const QString &title, const QString &subtitle, const QString &html);
    void setCopyVisible(bool visible);
    void focusBack();
    QTextBrowser *browser() const { return m_browser; }

signals:
    void backRequested();
    void copyRequested();

private:
    QToolButton *m_back = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QPushButton *m_copy = nullptr;
    QTextBrowser *m_browser = nullptr;
};
