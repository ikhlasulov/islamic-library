#include "reader/ReaderDetailPage.h"

#include "Common.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollBar>
#include <QSizePolicy>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

ReaderDetailPage::ReaderDetailPage(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *top = new QHBoxLayout;
    top->setSpacing(Ui::Metrics::mediumSpacing());

    m_back = new QToolButton(this);
    m_back->setAutoRaise(true);
    m_back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_back->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    top->addWidget(m_back);

    auto *heading = new QVBoxLayout;
    heading->setSpacing(0);
    m_title = new QLabel(this);
    m_title->setFont(Ui::headingFont(1));
    m_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    heading->addWidget(m_title);
    m_subtitle = Ui::mutedLabel({}, this);
    heading->addWidget(m_subtitle);
    top->addLayout(heading, 1);

    m_copy = new QPushButton(tr("Копировать"), this);
    m_copy->setIcon(Ui::icon({QStringLiteral("edit-copy")}));
    top->addWidget(m_copy, 0, Qt::AlignTop);
    layout->addLayout(top);

    m_browser = new QTextBrowser(this);
    m_browser->setOpenExternalLinks(false);
    m_browser->setFrameShape(QFrame::NoFrame);
    m_browser->setAccessibleName(tr("Текст"));
    Ui::setDocumentMargins(m_browser, Ui::Metrics::pageMargin());
    auto *readingPane = new Ui::ReadingPane(m_browser, this);
    layout->addWidget(readingPane, 1);

    connect(m_back, &QToolButton::clicked, this, &ReaderDetailPage::backRequested);
    connect(m_copy, &QPushButton::clicked, this, &ReaderDetailPage::copyRequested);
}

void ReaderDetailPage::setBackText(const QString &text) {
    m_back->setText(text);
    m_back->setAccessibleName(text);
    m_back->setToolTip(text);
}

void ReaderDetailPage::setContent(const QString &title, const QString &subtitle,
                                  const QString &html) {
    m_title->setText(title);
    m_subtitle->setText(subtitle);
    m_subtitle->setVisible(!subtitle.isEmpty());
    m_browser->setHtml(html);
    if (auto *bar = m_browser->verticalScrollBar()) {
        bar->setValue(0);
    }
}

void ReaderDetailPage::setCopyVisible(bool visible) {
    m_copy->setVisible(visible);
    m_copy->setEnabled(visible);
}

void ReaderDetailPage::focusBack() {
    m_back->setFocus(Qt::OtherFocusReason);
}
