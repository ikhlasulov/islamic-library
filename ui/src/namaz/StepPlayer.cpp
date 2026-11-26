#include "namaz/StepPlayer.h"

#include "Common.h"

#include <QApplication>
#include <QFontInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeyCombination>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

bool hasArabic(const QString &text) {
    for (const QChar &ch : text) {
        if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06FF) {
            return true;
        }
    }
    return false;
}

QString messageHtml(const NamazMessage &message) {
    const QString text = message.text;
    const QString escaped = text.toHtmlEscaped().replace(QLatin1Char('\n'),
                                                         QStringLiteral("<br>"));
    if (message.type == 2) {
        if (hasArabic(text)) {
            const QString family = Ui::arabicFont().family().toHtmlEscaped();
            const qreal base = QFontInfo(QApplication::font()).pointSizeF() > 0
                                   ? QFontInfo(QApplication::font()).pointSizeF()
                                   : 10.0;
            return QStringLiteral("<blockquote><p align=\"right\" dir=\"rtl\" "
                                  "style=\"font-family:'%1'; font-size:%2pt\">%3</p>"
                                  "</blockquote>")
                .arg(family, QString::number(base * 1.55, 'f', 1), escaped);
        }
        return QStringLiteral("<blockquote><p>%1</p></blockquote>").arg(escaped);
    }
    return QStringLiteral("<p>%1</p>").arg(escaped);
}

} // namespace

StepPlayer::StepPlayer(QWidget *parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::mediumSpacing());

    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::mediumSpacing());
    m_titleLabel = new QLabel(this);
    m_titleLabel->setFont(Ui::headingFont(2));
    heading->addWidget(m_titleLabel);
    heading->addStretch(1);
    m_counter = Ui::mutedLabel({}, this);
    m_counter->setFont(Ui::scaledFont(m_counter->font(), 0.95, true));
    m_counter->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    heading->addWidget(m_counter);
    layout->addLayout(heading);

    m_progress = new QProgressBar(this);
    m_progress->setTextVisible(false);
    m_progress->setMaximumHeight(qMax(6, Ui::Metrics::smallSpacing()));
    m_progress->setAccessibleName(tr("Прогресс шагов"));
    layout->addWidget(m_progress);

    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack, 1);

    m_stepPage = new QWidget(m_stack);
    auto *stepLayout = new QVBoxLayout(m_stepPage);
    stepLayout->setContentsMargins(0, 0, 0, 0);
    auto *splitter = new QSplitter(Qt::Horizontal, m_stepPage);
    splitter->setChildrenCollapsible(false);

    m_imagePanel = new QWidget(splitter);
    m_imageHost = new QVBoxLayout(m_imagePanel);
    m_imageHost->setContentsMargins(Ui::Metrics::smallSpacing(), Ui::Metrics::smallSpacing(),
                                   Ui::Metrics::smallSpacing(), Ui::Metrics::smallSpacing());
    m_imageHost->setSpacing(Ui::Metrics::smallSpacing());
    splitter->addWidget(m_imagePanel);

    m_text = new QTextBrowser(splitter);
    m_text->setOpenExternalLinks(false);
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->setAccessibleName(tr("Описание шага"));
    Ui::setDocumentMargins(m_text, 0);
    splitter->addWidget(m_text);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    stepLayout->addWidget(splitter, 1);
    m_stack->addWidget(m_stepPage);

    auto *finishPage = new QWidget(m_stack);
    auto *finishLayout = new QVBoxLayout(finishPage);
    finishLayout->setContentsMargins(Ui::Metrics::pageMargins());
    finishLayout->addStretch(1);
    auto *icon = new QLabel(finishPage);
    icon->setPixmap(QApplication::style()
                        ->standardIcon(QStyle::SP_DialogApplyButton)
                        .pixmap(48, 48));
    icon->setAlignment(Qt::AlignCenter);
    finishLayout->addWidget(icon);
    m_finishLabel = new QLabel(finishPage);
    m_finishLabel->setFont(Ui::headingFont(2));
    m_finishLabel->setAlignment(Qt::AlignCenter);
    m_finishLabel->setWordWrap(true);
    finishLayout->addWidget(m_finishLabel);
    finishLayout->addStretch(1);
    m_stack->addWidget(finishPage);

    auto *controls = new QHBoxLayout;
    m_back = new QPushButton(tr("Назад"), this);
    m_back->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    m_next = new QPushButton(tr("Далее"), this);
    m_next->setIcon(Ui::icon({QStringLiteral("go-next")}));
    controls->addWidget(m_back);
    controls->addStretch(1);
    controls->addWidget(m_next);
    layout->addLayout(controls);

    connect(m_back, &QPushButton::clicked, this, [this] {
        if (m_finished) {
            m_finished = false;
        } else {
            m_index = qMax(0, m_index - 1);
        }
        updateView();
    });
    connect(m_next, &QPushButton::clicked, this, [this] {
        if (m_finished) {
            emit done();
            return;
        }
        if (m_index < m_steps.size() - 1) {
            ++m_index;
        } else {
            m_finished = true;
        }
        updateView();
    });

    auto addShortcut = [this](int key, auto slot) {
        auto *shortcut = new QShortcut(QKeySequence(QKeyCombination(Qt::Key(key))), this);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, slot);
    };
    addShortcut(Qt::Key_Right, [this] { m_next->click(); });
    addShortcut(Qt::Key_Return, [this] { m_next->click(); });
    addShortcut(Qt::Key_Enter, [this] { m_next->click(); });
    addShortcut(Qt::Key_Left, [this] {
        if (m_finished || m_index > 0) {
            m_back->click();
        }
    });

    updateView();
}


void StepPlayer::setSteps(const QVector<NamazStep> &steps, const QString &title,
                          const QString &finishText, const QString &doneText,
                          const QString &imageBase) {
    m_steps = steps;
    m_title = title;
    m_finishText = finishText;
    m_doneText = doneText;
    m_imageBase = imageBase;
    m_index = 0;
    m_finished = false;
    m_titleLabel->setText(title);
    m_finishLabel->setText(finishText);
    updateView();
}

void StepPlayer::updateView() {
    if (m_steps.isEmpty()) {
        m_counter->setText(QString());
        m_progress->setRange(0, 1);
        m_progress->setValue(0);
        m_text->setHtml(QStringLiteral("<p>%1</p>").arg(tr("Данные не найдены.")));
        m_back->setEnabled(false);
        m_next->setEnabled(false);
        return;
    }

    m_next->setEnabled(true);
    m_progress->setRange(0, m_steps.size());
    m_counter->setText(m_finished
                           ? tr("Готово")
                           : tr("Шаг %1 из %2").arg(m_index + 1).arg(m_steps.size()));
    m_progress->setValue(m_finished ? m_steps.size() : m_index + 1);
    m_back->setEnabled(m_finished || m_index > 0);

    if (m_finished) {
        m_stack->setCurrentIndex(1);
        m_next->setText(m_doneText);
        m_next->setIcon(Ui::icon({QStringLiteral("dialog-ok")}));
        return;
    }

    m_stack->setCurrentIndex(0);
    const bool last = m_index == m_steps.size() - 1;
    m_next->setText(last ? tr("Завершить") : tr("Далее"));
    m_next->setIcon(Ui::icon({last ? QStringLiteral("dialog-ok")
                                   : QStringLiteral("go-next")}));
    const NamazStep &step = m_steps.at(m_index);
    buildIllustrations();
    m_text->setHtml(stepHtml(step));
    m_text->verticalScrollBar()->setValue(0);
}

void StepPlayer::clearIllustrations() {
    while (QLayoutItem *item = m_imageHost->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            delete widget;
        }
        delete item;
    }
}

void StepPlayer::buildIllustrations() {
    clearIllustrations();
    const NamazStep &step = m_steps.at(m_index);
    if (step.images.isEmpty()) {
        m_imagePanel->setVisible(false);
        return;
    }
    m_imagePanel->setVisible(true);

    QWidget *host = new QWidget(m_imagePanel);
    auto *layout = step.vertical ? static_cast<QBoxLayout *>(new QVBoxLayout(host))
                                 : static_cast<QBoxLayout *>(new QHBoxLayout(host));
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());
    for (const QString &name : step.images) {
        auto *image = new Ui::ScaledImageLabel(host);
        const QString path = m_imageBase + QLatin1Char('/') + name + QStringLiteral(".png");
        image->setImage(path);
        layout->addWidget(image, 1);
    }
    m_imageHost->addWidget(host, 1);
}

QString StepPlayer::stepHtml(const NamazStep &step) const {
    QString html = QStringLiteral("<html><body>");
    if (!step.rakat.isEmpty()) {
        html += QStringLiteral("<p><i>%1</i></p>").arg(step.rakat.toHtmlEscaped());
    }
    if (!step.title.isEmpty()) {
        html += QStringLiteral("<h2>%1</h2>").arg(step.title.toHtmlEscaped());
    }
    if (!step.titleInfo.isEmpty()) {
        html += QStringLiteral("<p><i>%1</i></p>").arg(step.titleInfo.toHtmlEscaped());
    }
    for (const NamazMessage &message : step.messages) {
        html += messageHtml(message);
    }
    html += QStringLiteral("</body></html>");
    return html;
}
