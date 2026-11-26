#include "namaz/StepPlayer.h"

#include "Common.h"

#include <QApplication>
#include <QBoxLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeyEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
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
    m_counter->setFont(Ui::monoFont(0.85, true));
    m_counter->setFrameShape(QFrame::StyledPanel);
    m_counter->setFrameShadow(QFrame::Plain);
    m_counter->setMargin(1);
    m_counter->setContentsMargins(6, 2, 6, 2);
    m_counter->setAlignment(Qt::AlignCenter);
    heading->addWidget(m_counter);
    layout->addLayout(heading);

    m_progress = new Ui::ProgressBar(this);
    m_progress->setAccessibleName(tr("Прогресс шагов"));
    layout->addWidget(m_progress);

    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack, 1);

    m_stepPage = new QWidget(m_stack);
    auto *stepLayout = new QVBoxLayout(m_stepPage);
    stepLayout->setContentsMargins(0, 0, 0, 0);

    auto *card = new Ui::Card(m_stepPage);
    card->setObjectName(QStringLiteral("stepCard"));
    const int cardPadding = qMax(16, Ui::Metrics::largeSpacing());
    card->body()->setContentsMargins(cardPadding, cardPadding, cardPadding, cardPadding);
    m_stepLayout = new QBoxLayout(QBoxLayout::LeftToRight);
    m_stepLayout->setContentsMargins(0, 0, 0, 0);
    m_stepLayout->setSpacing(qMax(16, Ui::Metrics::largeSpacing()));
    card->body()->addLayout(m_stepLayout, 1);

    m_imagePanel = new QFrame(card);
    m_imagePanel->setFrameShape(QFrame::StyledPanel);
    m_imagePanel->setFrameShadow(QFrame::Plain);
    m_imagePanel->setBackgroundRole(QPalette::Button);
    m_imagePanel->setAutoFillBackground(true);
    m_imageHost = new QVBoxLayout(m_imagePanel);
    const int imagePadding = qMax(16, Ui::Metrics::largeSpacing());
    m_imageHost->setContentsMargins(imagePadding, imagePadding,
                                    imagePadding, imagePadding);
    m_imageHost->setSpacing(Ui::Metrics::mediumSpacing());
    m_stepLayout->addWidget(m_imagePanel, 2);

    m_textScroll = new QScrollArea(card);
    m_textScroll->setWidgetResizable(true);
    m_textScroll->setFrameShape(QFrame::NoFrame);
    m_textScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_textScroll->setBackgroundRole(QPalette::AlternateBase);
    m_textScroll->viewport()->setBackgroundRole(QPalette::AlternateBase);
    m_textScroll->viewport()->setAutoFillBackground(true);
    m_textScroll->setAccessibleName(tr("Описание шага"));
    m_textScroll->setMinimumWidth(Ui::Metrics::gridUnit() * 10);
    m_textHost = new QWidget(m_textScroll);
    m_textHost->setBackgroundRole(QPalette::AlternateBase);
    m_textHost->setAutoFillBackground(true);
    m_textLayout = new QVBoxLayout(m_textHost);
    m_textLayout->setContentsMargins(Ui::Metrics::smallSpacing(), 0,
                                     Ui::Metrics::smallSpacing(), 0);
    m_textLayout->setSpacing(Ui::Metrics::mediumSpacing());
    m_textScroll->setWidget(m_textHost);
    m_stepLayout->addWidget(m_textScroll, 3);
    stepLayout->addWidget(card, 1);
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
        m_stack->setCurrentIndex(0);
        Ui::clearLayout(m_textLayout);
        m_textLayout->addWidget(Ui::mutedLabel(tr("Данные не найдены."), m_textHost));
        m_textLayout->addStretch(1);
        m_back->setVisible(false);
        m_next->setEnabled(false);
        return;
    }

    m_next->setEnabled(true);
    m_progress->setRange(0, m_steps.size());
    m_counter->setText(m_finished
                           ? QStringLiteral("✓")
                           : QStringLiteral("%1 / %2").arg(m_index + 1).arg(m_steps.size()));
    m_progress->setValue(m_finished ? m_steps.size() : m_index + 1);
    m_back->setVisible(m_finished || m_index > 0);
    m_back->setEnabled(m_finished || m_index > 0);
    m_back->setIcon(Ui::icon({m_finished ? QStringLiteral("edit-undo")
                                         : QStringLiteral("go-previous")},
                             style()->standardIcon(m_finished ? QStyle::SP_ArrowBack
                                                              : QStyle::SP_ArrowLeft)));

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
    rebuildText(step);
    m_textScroll->verticalScrollBar()->setValue(0);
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
        image->setMinimumSize(120, 120);
        image->setMaximumSize(420, 520);
        const QString path = m_imageBase + QLatin1Char('/') + name + QStringLiteral(".png");
        image->setImage(path);
        layout->addWidget(image, 1, Qt::AlignCenter);
    }
    m_imageHost->addWidget(host, 1);
}

void StepPlayer::rebuildText(const NamazStep &step) {
    Ui::clearLayout(m_textLayout);

    if (!step.rakat.isEmpty()) {
        auto *rakat = Ui::captionLabel(step.rakat, m_textHost);
        m_textLayout->addWidget(rakat);
    }
    if (!step.title.isEmpty()) {
        auto *title = new QLabel(step.title, m_textHost);
        title->setFont(Ui::headingFont(2));
        title->setWordWrap(true);
        title->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_textLayout->addWidget(title);
    }
    if (!step.titleInfo.isEmpty()) {
        auto *info = Ui::mutedLabel(step.titleInfo, m_textHost);
        info->setFont(Ui::scaledFont(info->font(), 0.95));
        m_textLayout->addWidget(info);
    }

    for (const NamazMessage &message : step.messages) {
        if (message.type == 2) {
            auto *quote = new QFrame(m_textHost);
            quote->setFrameShape(QFrame::StyledPanel);
            quote->setFrameShadow(QFrame::Plain);
            quote->setBackgroundRole(QPalette::Button);
            quote->setAutoFillBackground(true);
            quote->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

            auto *quoteLayout = new QHBoxLayout(quote);
            quoteLayout->setContentsMargins(0, 0, 0, 0);
            quoteLayout->setSpacing(0);

            auto *accent = new QFrame(quote);
            accent->setFixedWidth(2);
            accent->setBackgroundRole(QPalette::Mid);
            accent->setAutoFillBackground(true);
            quoteLayout->addWidget(accent);

            auto *body = new QWidget(quote);
            auto *bodyLayout = new QVBoxLayout(body);
            bodyLayout->setContentsMargins(Ui::Metrics::mediumSpacing(),
                                           Ui::Metrics::smallSpacing() + 2,
                                           Ui::Metrics::mediumSpacing(),
                                           Ui::Metrics::smallSpacing() + 2);
            if (hasArabic(message.text)) {
                auto *label = Ui::arabicLabel(body);
                label->setFont(Ui::arabicFont(1.55));
                label->setText(message.text);
                label->setTextInteractionFlags(Qt::TextSelectableByMouse);
                bodyLayout->addWidget(label);
            } else {
                auto *label = Ui::bodyLabel(message.text, body);
                label->setTextInteractionFlags(Qt::TextSelectableByMouse);
                bodyLayout->addWidget(label);
            }
            quoteLayout->addWidget(body, 1);
            m_textLayout->addWidget(quote);
        } else {
            auto *label = Ui::bodyLabel(message.text, m_textHost);
            label->setTextInteractionFlags(Qt::TextSelectableByMouse);
            m_textLayout->addWidget(label);
        }
    }
    m_textLayout->addStretch(1);
}

void StepPlayer::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (m_stepLayout) {
        m_stepLayout->setDirection(width() < Ui::Metrics::gridUnit() * 36
                                       ? QBoxLayout::TopToBottom
                                       : QBoxLayout::LeftToRight);
    }
}

void StepPlayer::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Return
        || event->key() == Qt::Key_Enter) {
        m_next->click();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Left) {
        if (m_finished || m_index > 0) {
            m_back->click();
        }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
