#include "namaz/NamazView.h"

#include "Common.h"
#include "DataStore.h"

#include <QApplication>
#include <QCommandLinkButton>
#include <QEvent>
#include <QTimer>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QFontMetrics>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QPixmap>
#include <QScrollArea>
#include <QSplitter>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QString escaped(const QString &text) {
    return text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

QString aboutBlocksHtml(const QJsonArray &blocks) {
    QString html;
    for (const QJsonValue &value : blocks) {
        const QJsonObject block = value.toObject();
        const QString type = valueOr(block, "type");
        if (type == QLatin1String("p")) {
            html += QStringLiteral("<p>%1</p>").arg(escaped(valueOr(block, "text")));
        } else if (type == QLatin1String("bullets")) {
            html += QStringLiteral("<ul>");
            for (const QJsonValue &item : block.value(QStringLiteral("items")).toArray()) {
                html += QStringLiteral("<li>%1</li>").arg(escaped(item.toString()));
            }
            html += QStringLiteral("</ul>");
        } else if (type == QLatin1String("quote")) {
            html += QStringLiteral("<blockquote><p>%1</p></blockquote>")
                        .arg(escaped(valueOr(block, "text")));
        } else if (type == QLatin1String("box")) {
            const QString title = valueOr(block, "title");
            const QString subtitle = valueOr(block, "subtitle");
            if (!title.isEmpty()) {
                html += QStringLiteral("<h3>%1</h3>").arg(title.toHtmlEscaped());
            }
            if (!subtitle.isEmpty()) {
                html += QStringLiteral("<p><i>%1</i></p>").arg(subtitle.toHtmlEscaped());
            }
            html += aboutBlocksHtml(block.value(QStringLiteral("blocks")).toArray());
        }
    }
    return html;
}

} // namespace

NamazView::NamazView(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
    m_i18n = m_data.namazI18n();
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack);

    m_prayersPage = new QWidget(m_stack);
    buildPrayersPage();
    m_stack->addWidget(m_prayersPage);

    m_stepPage = new QWidget(m_stack);
    buildStepPage();
    m_stack->addWidget(m_stepPage);

    m_positionsPage = new QWidget(m_stack);
    buildPositionsPage();
    m_stack->addWidget(m_positionsPage);

    m_aboutPage = new QWidget(m_stack);
    buildAboutPage();
    m_stack->addWidget(m_aboutPage);

    showPrayers();
}

QWidget *NamazView::header(const QString &title, const QString &subtitle) {
    auto *widget = new QWidget(this);
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(Ui::Metrics::pageMargins());
    layout->setSpacing(0);
    auto *titleLabel = new QLabel(title, widget);
    titleLabel->setFont(Ui::headingFont(1));
    layout->addWidget(titleLabel);
    if (!subtitle.isEmpty()) {
        auto *subtitleLabel = Ui::mutedLabel(subtitle, widget);
        layout->addWidget(subtitleLabel);
    }
    return widget;
}

void NamazView::buildPrayersPage() {
    auto *layout = new QVBoxLayout(m_prayersPage);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(header(trKey(QStringLiteral("namaz.title"), tr("Намаз")),
                             tr("Пошаговое обучение совершению молитвы")));

    m_prayerScroll = new QScrollArea(m_prayersPage);
    m_prayerScroll->setWidgetResizable(true);
    m_prayerScroll->setFrameShape(QFrame::NoFrame);
    auto *body = new QWidget(m_prayerScroll);
    m_prayerGrid = new QGridLayout(body);
    m_prayerGrid->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::smallSpacing(),
                                     Ui::Metrics::pageMargin(), Ui::Metrics::pageMargin());
    m_prayerGrid->setHorizontalSpacing(Ui::Metrics::mediumSpacing());
    m_prayerGrid->setVerticalSpacing(Ui::Metrics::mediumSpacing());
    m_prayerScroll->setWidget(body);
    m_prayerScroll->viewport()->installEventFilter(this);
    layout->addWidget(m_prayerScroll, 1);
    buildPrayerCards();
}

void NamazView::buildPrayerCards() {
    const struct {
        const char *key;
        const char *fallback;
    } prayers[] = {
        {"fajr", "Фаджр"},    {"dhuhr", "Зухр"},   {"asr", "Аср"},
        {"maghrib", "Магриб"}, {"isha", "Иша"},    {"vitir", "Витр"},
    };

    for (const auto &entry : prayers) {
        const QString key = QString::fromLatin1(entry.key);
        const QString name = trKey(QStringLiteral("namaz.%1_name").arg(key),
                                   tr(entry.fallback));
        const QString subtitle = trKey(QStringLiteral("namaz.%1_subtitle").arg(key));
        const QString rakaats = trKey(QStringLiteral("namaz.%1_rakaats").arg(key));
        const QString duration = trKey(QStringLiteral("namaz.%1_duration").arg(key));

        auto *button = new QCommandLinkButton(name, m_prayerScroll->widget());

        QStringList details;
        if (!subtitle.isEmpty()
            && subtitle != QStringLiteral("namaz.%1_subtitle").arg(key)) {
            details << subtitle;
        }
        if (!rakaats.isEmpty() || !duration.isEmpty()) {
            details << tr("Ракааты: %1 · Время: %2").arg(rakaats, duration);
        }
        button->setDescription(details.join(QLatin1Char('\n')));
        button->setToolTip(tr("Открыть урок"));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        button->setMinimumWidth(Ui::Metrics::gridUnit() * 15);
        m_prayerCards.append(button);
        connect(button, &QCommandLinkButton::clicked, this,
                [this, key] { showPrayer(key); });
    }
    relayoutPrayerCards();
}

void NamazView::relayoutPrayerCards() {
    if (!m_prayerGrid || m_prayerCards.isEmpty()) {
        return;
    }
    while (QLayoutItem *item = m_prayerGrid->takeAt(0)) {
        delete item;
    }
    const int width = m_prayerScroll->viewport()->width() - 2 * Ui::Metrics::pageMargin();
    const int spacing = Ui::Metrics::mediumSpacing();
    const int minimumCard = Ui::Metrics::gridUnit() * 15;
    const int columns = qMax(1, qMin(3, (width + spacing) / qMax(1, minimumCard + spacing)));
    for (int index = 0; index < m_prayerCards.size(); ++index) {
        m_prayerGrid->addWidget(m_prayerCards.at(index), index / columns,
                                index % columns);
    }
    for (int column = 0; column < 3; ++column) {
        m_prayerGrid->setColumnStretch(column, column < columns ? 1 : 0);
    }
    m_prayerGrid->setRowStretch(m_prayerGrid->rowCount(), 1);
}

void NamazView::buildStepPage() {
    auto *layout = new QVBoxLayout(m_stepPage);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *top = new QWidget(m_stepPage);
    auto *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::pageMargin(),
                                  Ui::Metrics::pageMargin(), 0);
    auto *back = new QToolButton(top);
    back->setText(tr("Назад"));
    back->setAutoRaise(true);
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    topLayout->addWidget(back);
    topLayout->addStretch(1);
    layout->addWidget(top);

    auto *content = new QWidget(m_stepPage);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(Ui::Metrics::pageMargins());
    m_player = new StepPlayer(content);
    contentLayout->addWidget(m_player, 1);
    layout->addWidget(content, 1);

    connect(back, &QToolButton::clicked, this, &NamazView::prayersRequested);
    connect(m_player, &StepPlayer::done, this, &NamazView::prayersRequested);
}

void NamazView::buildPositionsPage() {
    auto *layout = new QVBoxLayout(m_positionsPage);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(header(trKey(QStringLiteral("education.title_positions"),
                                   tr("Позы намаза")),
                             trKey(QStringLiteral("education.item_2_message"))));

    m_positions = new QListWidget(m_positionsPage);
    m_positions->setViewMode(QListView::IconMode);
    m_positions->setMovement(QListView::Static);
    m_positions->setResizeMode(QListView::Adjust);
    const QSize positionIcon(160, 160);
    const int textHeight = 4 * QFontMetrics(m_positions->font()).lineSpacing();
    m_positions->setIconSize(positionIcon);
    m_positions->setGridSize(QSize(positionIcon.width() + 2 * Ui::Metrics::pageMargin(),
                                   positionIcon.height() + textHeight));
    m_positions->setSpacing(Ui::Metrics::smallSpacing());
    m_positions->setWordWrap(true);
    m_positions->setUniformItemSizes(true);
    m_positions->setSelectionMode(QAbstractItemView::SingleSelection);
    m_positions->setFrameShape(QFrame::NoFrame);

    const struct {
        const char *file;
        const char *description;
    } entries[] = {
        {"takbir", "takbir"},       {"qiyom", "qiyom"},
        {"ruku", "ruku"},           {"sajda", "sajda"},
        {"jalsa", "jalsa"},         {"jalsa-tashahhud", "tashahhud"},
        {"salam-left", "salam"},    {"straight", "straight"},
        {"dua", "dua"},
    };
    for (const auto &entry : entries) {
        const QString file = QString::fromLatin1(entry.file);
        const QString descKey = QString::fromLatin1(entry.description);
        const QString name =
            trKey(QStringLiteral("education.pos_%1").arg(descKey), file);
        const QString description =
            trKey(QStringLiteral("education.pos_%1_desc").arg(descKey));

        const QPixmap source(QStringLiteral(":/assets/namaz/education/%1.png").arg(file));
        auto *item = new QListWidgetItem(m_positions);
        item->setText(name);
        if (!source.isNull()) {
            item->setIcon(QIcon(source.scaled(positionIcon, Qt::KeepAspectRatio,
                                              Qt::SmoothTransformation)));
        }
        item->setData(Qt::UserRole, file);
        item->setData(Qt::UserRole + 1, description);
        item->setToolTip(description);
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
    }
    auto *listWrap = new QWidget(m_positionsPage);
    auto *listLayout = new QVBoxLayout(listWrap);
    listLayout->setContentsMargins(Ui::Metrics::pageMargin(),
                                   Ui::Metrics::smallSpacing(),
                                   Ui::Metrics::pageMargin(), Ui::Metrics::pageMargin());
    listLayout->addWidget(m_positions, 1);
    layout->addWidget(listWrap, 1);
    connect(m_positions, &QListWidget::itemClicked, this, &NamazView::openPosition);
    connect(m_positions, &QListWidget::itemActivated, this, &NamazView::openPosition);

    m_positionPage = new QWidget(m_stack);
    auto *positionLayout = new QVBoxLayout(m_positionPage);
    positionLayout->setContentsMargins(Ui::Metrics::pageMargins());
    positionLayout->setSpacing(Ui::Metrics::smallSpacing());

    auto *positionTop = new QHBoxLayout;
    m_positionBack = new QToolButton(m_positionPage);
    m_positionBack->setText(tr("К позам"));
    m_positionBack->setAutoRaise(true);
    m_positionBack->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_positionBack->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    positionTop->addWidget(m_positionBack);
    m_positionTitle = new QLabel(m_positionPage);
    m_positionTitle->setFont(Ui::headingFont(1));
    positionTop->addWidget(m_positionTitle);
    positionTop->addStretch(1);
    positionLayout->addLayout(positionTop);

    auto *positionSplitter = new QSplitter(Qt::Horizontal, m_positionPage);
    positionSplitter->setChildrenCollapsible(false);
    m_positionImage = new Ui::ScaledImageLabel(positionSplitter);
    m_positionImage->setMinimumSize(260, 260);
    positionSplitter->addWidget(m_positionImage);
    m_positionText = new QTextBrowser(positionSplitter);
    m_positionText->setFrameShape(QFrame::NoFrame);
    m_positionText->setOpenExternalLinks(false);
    m_positionText->setAccessibleName(tr("Описание позы"));
    Ui::setDocumentMargins(m_positionText, Ui::Metrics::pageMargin());
    positionSplitter->addWidget(m_positionText);
    positionSplitter->setStretchFactor(0, 3);
    positionSplitter->setStretchFactor(1, 2);
    positionLayout->addWidget(positionSplitter, 1);
    connect(m_positionBack, &QToolButton::clicked, this,
            [this] { m_stack->setCurrentWidget(m_positionsPage); });
    m_stack->addWidget(m_positionPage);
}

void NamazView::buildAboutPage() {
    auto *layout = new QVBoxLayout(m_aboutPage);
    layout->setContentsMargins(0, 0, 0, 0);
    m_aboutStack = new QStackedWidget(m_aboutPage);
    layout->addWidget(m_aboutStack);

    auto *listPage = new QWidget(m_aboutStack);
    auto *listLayout = new QVBoxLayout(listPage);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addWidget(header(trKey(QStringLiteral("education.item_1_title"),
                                       tr("Все о намазе")),
                                  trKey(QStringLiteral("education.item_1_message"))));
    m_aboutList = new QListWidget(listPage);
    m_aboutList->setUniformItemSizes(true);
    m_aboutList->setFrameShape(QFrame::NoFrame);
    const QJsonArray list =
        m_i18n.value(QStringLiteral("about_namaz")).toObject()
            .value(QStringLiteral("list")).toArray();
    for (const QJsonValue &value : list) {
        const QJsonObject item = value.toObject();
        auto *row = new QListWidgetItem(valueOr(item, "title"), m_aboutList);
        const QString subtitle = valueOr(item, "subtitle");
        row->setToolTip(subtitle);
    }
    listLayout->addWidget(m_aboutList, 1);
    m_aboutStack->addWidget(listPage);

    auto *detailPage = new QWidget(m_aboutStack);
    auto *detailLayout = new QVBoxLayout(detailPage);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    auto *top = new QWidget(detailPage);
    auto *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::pageMargin(),
                                  Ui::Metrics::pageMargin(), 0);
    m_aboutBack = new QToolButton(top);
    m_aboutBack->setText(tr("Ко всем темам"));
    m_aboutBack->setAutoRaise(true);
    m_aboutBack->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_aboutBack->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    topLayout->addWidget(m_aboutBack);
    topLayout->addStretch(1);
    detailLayout->addWidget(top);

    m_aboutTitle = new QLabel(detailPage);
    QFont titleFont = Ui::headingFont(1);
    m_aboutTitle->setFont(titleFont);
    m_aboutTitle->setContentsMargins(Ui::Metrics::pageMargin(), 0,
                                     Ui::Metrics::pageMargin(), 0);
    detailLayout->addWidget(m_aboutTitle);

    m_aboutText = new QTextBrowser(detailPage);
    m_aboutText->setFrameShape(QFrame::NoFrame);
    m_aboutText->setOpenExternalLinks(false);
    m_aboutText->setAccessibleName(tr("Текст раздела"));
    Ui::setDocumentMargins(m_aboutText, Ui::Metrics::pageMargin());
    auto *aboutPane = new Ui::ReadingPane(m_aboutText, detailPage);
    detailLayout->addWidget(aboutPane, 1);
    m_aboutStack->addWidget(detailPage);

    connect(m_aboutList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        openAboutSectionFromList(m_aboutList->row(item));
    });
    connect(m_aboutList, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        openAboutSectionFromList(m_aboutList->row(item));
    });
    connect(m_aboutBack, &QToolButton::clicked, this,
            [this] { m_aboutStack->setCurrentIndex(0); });
}

void NamazView::showPrayers() {
    m_stack->setCurrentWidget(m_prayersPage);
    QTimer::singleShot(0, this, &NamazView::relayoutPrayerCards);
}

void NamazView::showPrayer(const QString &key) {
    const QVector<NamazStep> steps = resolveSteps(key);
    if (steps.isEmpty()) {
        return;
    }
    const QString fallbackName =
        valueOr(m_data.namazPrayer(key), "name", key);
    const QString name =
        trKey(QStringLiteral("namaz.%1_name").arg(key), fallbackName);
    m_player->setSteps(steps, name,
                       trKey(QStringLiteral("namaz.last_info_title"),
                             tr("Намаз завершён")),
                       trKey(QStringLiteral("namaz.done"), tr("Готово")),
                       QStringLiteral(":/assets/namaz/education"));
    m_stack->setCurrentWidget(m_stepPage);
    m_player->setFocus();
}

QVector<NamazStep> NamazView::resolveSteps(const QString &key) {
    QVector<NamazStep> steps;
    const QJsonArray resolved = m_data.resolvePrayer(key);
    for (const QJsonValue &value : resolved) {
        const QJsonObject object = value.toObject();
        NamazStep step;
        step.title = valueOr(object, "title");
        step.titleInfo = valueOr(object, "titleInfo");
        step.rakat = valueOr(object, "rakat");
        step.vertical = valueOr(object, "imageLayout") == QLatin1String("vertical");
        for (const QJsonValue &image : object.value(QStringLiteral("images")).toArray()) {
            if (image.isString()) {
                step.images.append(image.toString());
            }
        }
        for (const QJsonValue &message :
             object.value(QStringLiteral("messages")).toArray()) {
            const QJsonObject item = message.toObject();
            NamazMessage entry;
            entry.type = item.value(QStringLiteral("type")).toInt(1);
            entry.text = valueOr(item, "text");
            step.messages.append(entry);
        }
        steps.append(step);
    }
    return steps;
}

void NamazView::showTaharat() {
    m_player->setSteps(taharatSteps(),
                       trKey(QStringLiteral("taharat.wudu_title"),
                             tr("Омовение (вуду)")),
                       tr("Омовение завершено"), tr("Готово"),
                       QStringLiteral(":/assets/namaz/taharat"));
    m_stack->setCurrentWidget(m_stepPage);
    m_player->setFocus();
}

QVector<NamazStep> NamazView::taharatSteps() const {
    QVector<NamazStep> steps;
    NamazStep intention;
    intention.title = trKey(QStringLiteral("taharat.title_full_0"), tr("Намерение"));
    intention.rakat = tr("Шаг 1");
    intention.images = {QStringLiteral("step_1")};
    for (const char *key : {"niyat_intro", "niyat_p1", "niyat_p2", "niyat_p3",
                            "auzu", "niyat_p4"}) {
        const QString text = trKey(QStringLiteral("taharat.") + QString::fromLatin1(key));
        if (!text.isEmpty() && !text.startsWith(QStringLiteral("taharat."))) {
            intention.messages.append({1, text});
        }
    }
    steps.append(intention);

    for (int number = 1; number <= 8; ++number) {
        NamazStep step;
        step.title = trKey(QStringLiteral("taharat.title_full_%1").arg(number),
                           tr("Шаг %1").arg(number));
        step.rakat = tr("Шаг %1").arg(number + 1);
        step.images = {QStringLiteral("step_%1").arg(number)};
        const QString text =
            trKey(QStringLiteral("taharat.step_%1").arg(number));
        if (!text.isEmpty() && !text.startsWith(QStringLiteral("taharat."))) {
            step.messages.append({1, text});
        }
        steps.append(step);
    }
    return steps;
}

void NamazView::showPositions() {
    m_stack->setCurrentWidget(m_positionsPage);
}

void NamazView::showAbout() {
    m_aboutStack->setCurrentIndex(0);
    m_stack->setCurrentWidget(m_aboutPage);
}

void NamazView::showAboutSection(int index) {
    updateAboutDetail(index);
    m_aboutStack->setCurrentIndex(1);
    m_stack->setCurrentWidget(m_aboutPage);
}

void NamazView::openAboutSectionFromList(int listIndex) {
    showAboutSection(listIndex + 1);
}

void NamazView::updateAboutDetail(int index) {
    const QJsonArray sections =
        m_i18n.value(QStringLiteral("about_namaz")).toObject()
            .value(QStringLiteral("sections")).toArray();
    if (index < 1 || index > sections.size()) {
        m_aboutTitle->clear();
        m_aboutText->clear();
        return;
    }
    const QJsonObject section = sections.at(index - 1).toObject();
    m_aboutTitle->setText(valueOr(section, "title"));
    m_aboutText->setHtml(
        QStringLiteral("<html><body>%1</body></html>")
            .arg(aboutBlocksHtml(section.value(QStringLiteral("blocks")).toArray())));
    m_aboutText->verticalScrollBar()->setValue(0);
}

void NamazView::openPosition(QListWidgetItem *item) {
    if (!item) {
        return;
    }
    const QString file = item->data(Qt::UserRole).toString();
    const QString description = item->data(Qt::UserRole + 1).toString();

    m_positionTitle->setText(item->text());
    m_positionImage->setImage(
        QStringLiteral(":/assets/namaz/education/%1.png").arg(file));
    m_positionText->setHtml(QStringLiteral("<p>%1</p>").arg(escaped(description)));
    m_positionText->verticalScrollBar()->setValue(0);
    m_stack->setCurrentWidget(m_positionPage);
    m_positionBack->setFocus(Qt::OtherFocusReason);
}

QString NamazView::trKey(const QString &key, const QString &fallback) const {
    return Ui::Text::i18n(m_i18n, key, fallback);
}

void NamazView::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    relayoutPrayerCards();
}

bool NamazView::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_prayerScroll->viewport() && event->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, &NamazView::relayoutPrayerCards);
    }
    return QWidget::eventFilter(watched, event);
}
