#include "namaz/NamazView.h"

#include "Common.h"
#include "DataStore.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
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

QLabel *cardText(const QString &text, QWidget *parent, const QFont &font,
                 bool muted = false, Qt::Alignment alignment = Qt::AlignLeft) {
    auto *label = new QLabel(text, parent);
    label->setFont(font);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::NoTextInteraction);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setAlignment(alignment | Qt::AlignVCenter);
    if (muted) {
        label->setForegroundRole(QPalette::PlaceholderText);
    }
    return label;
}

QWidget *quoteBlock(const QString &text, QWidget *parent) {
    auto *frame = new QFrame(parent);
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setFrameShadow(QFrame::Plain);
    frame->setBackgroundRole(QPalette::AlternateBase);
    frame->setAutoFillBackground(true);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(Ui::Metrics::mediumSpacing(), Ui::Metrics::mediumSpacing(),
                               Ui::Metrics::mediumSpacing(), Ui::Metrics::mediumSpacing());
    auto *label = Ui::bodyLabel(text, frame);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    return frame;
}

void addAboutBlocks(QVBoxLayout *layout, const QJsonArray &blocks, QWidget *parent) {
    for (const QJsonValue &value : blocks) {
        const QJsonObject block = value.toObject();
        const QString type = valueOr(block, "type");
        if (type == QLatin1String("p")) {
            const QString text = valueOr(block, "text");
            if (!text.isEmpty()) {
                auto *label = Ui::bodyLabel(text, parent);
                label->setTextInteractionFlags(Qt::TextSelectableByMouse);
                layout->addWidget(label);
            }
        } else if (type == QLatin1String("bullets")) {
            for (const QJsonValue &item : block.value(QStringLiteral("items")).toArray()) {
                auto *label = Ui::bodyLabel(QStringLiteral("• %1").arg(item.toString()),
                                            parent);
                label->setContentsMargins(Ui::Metrics::mediumSpacing(), 0, 0, 0);
                label->setTextInteractionFlags(Qt::TextSelectableByMouse);
                layout->addWidget(label);
            }
        } else if (type == QLatin1String("quote")) {
            layout->addWidget(quoteBlock(valueOr(block, "text"), parent));
        } else if (type == QLatin1String("box")) {
            auto *card = new Ui::Card(parent);
            auto *cardLayout = card->body();
            const QString title = valueOr(block, "title");
            const QString subtitle = valueOr(block, "subtitle");
            if (!title.isEmpty()) {
                auto *titleLabel = new QLabel(title, card);
                titleLabel->setFont(Ui::scaledFont(titleLabel->font(), 1.0, true));
                titleLabel->setWordWrap(true);
                titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
                cardLayout->addWidget(titleLabel);
            }
            if (!subtitle.isEmpty()) {
                auto *subtitleLabel = Ui::mutedLabel(subtitle, card);
                subtitleLabel->setFont(Ui::scaledFont(subtitleLabel->font(), 0.9));
                cardLayout->addWidget(subtitleLabel);
            }
            addAboutBlocks(cardLayout, block.value(QStringLiteral("blocks")).toArray(),
                           card);
            layout->addWidget(card);
        }
    }
}

class PositionOverlay : public Ui::Overlay {
public:
    PositionOverlay(const QString &name, const QString &description,
                    const QString &resourcePath, QWidget *parent)
        : Overlay(parent) {
        setObjectName(QStringLiteral("detailOverlay"));
        setPreferredPanelSize(QSize(540, 680));

        auto *titleRow = new QHBoxLayout;
        titleRow->setSpacing(Ui::Metrics::smallSpacing());
        auto *title = new QLabel(name, this);
        title->setObjectName(QStringLiteral("detailTitle"));
        title->setFont(Ui::headingFont(2));
        title->setWordWrap(true);
        title->setTextInteractionFlags(Qt::TextSelectableByMouse);
        titleRow->addWidget(title, 1);
        auto *close = new QToolButton(this);
        close->setIcon(Ui::icon({QStringLiteral("window-close")},
                                style()->standardIcon(QStyle::SP_DialogCloseButton)));
        close->setAutoRaise(true);
        close->setToolTip(tr("Закрыть"));
        close->setAccessibleName(tr("Закрыть"));
        connect(close, &QToolButton::clicked, this, &Ui::Overlay::closeOverlay);
        titleRow->addWidget(close, 0, Qt::AlignTop);
        panelLayout()->addLayout(titleRow);
        panelLayout()->addWidget(Ui::mutedLabel(tr("Положение молящегося"), this));

        auto *image = new Ui::ScaledImageLabel(this);
        image->setMinimumSize(220, 220);
        image->setMaximumHeight(400);
        image->setImage(resourcePath);
        panelLayout()->addWidget(image, 1);

        auto *box = new Ui::Card(this);
        auto *descriptionLabel = Ui::bodyLabel(description, box);
        descriptionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        box->body()->addWidget(descriptionLabel);
        panelLayout()->addWidget(box);

        auto *actions = new QHBoxLayout;
        actions->addStretch(1);
        auto *closeButton = new QPushButton(tr("Закрыть"), this);
        closeButton->setIcon(Ui::icon({QStringLiteral("dialog-ok")}));
        connect(closeButton, &QPushButton::clicked, this, &Ui::Overlay::closeOverlay);
        actions->addWidget(closeButton);
        panelLayout()->addLayout(actions);
    }
};

} // namespace

NamazView::NamazView(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
    m_i18n = m_data.namazI18n();
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack);

    buildPrayersPage();
    buildStepPage();
    buildPositionsPage();
    buildAboutPage();

    m_stack->addWidget(m_prayersPage);
    m_stack->addWidget(m_stepPage);
    m_stack->addWidget(m_positionsPage);
    m_stack->addWidget(m_aboutPage);

    showPrayers();
}

QWidget *NamazView::pageHeader(const QString &title, const QString &subtitle) {
    auto *widget = new QWidget;
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, Ui::Metrics::smallSpacing());
    layout->setSpacing(2);
    auto *titleLabel = new QLabel(title, widget);
    titleLabel->setFont(Ui::headingFont(2));
    titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(titleLabel);
    if (!subtitle.isEmpty()) {
        layout->addWidget(Ui::mutedLabel(subtitle, widget));
    }
    return widget;
}

void NamazView::buildPrayersPage() {
    auto *page = new Ui::ScrollPage;
    page->setObjectName(QStringLiteral("namazPrayersPage"));
    m_prayersPage = page;

    auto *layout = page->contentLayout();
    layout->addWidget(pageHeader(trKey(QStringLiteral("namaz.title"), tr("Намаз")),
                                 tr("Пошаговое обучение совершению молитвы")));
    m_prayerGrid = new Ui::CardGrid(page->content());
    m_prayerGrid->setMinimumCardWidth(260);
    m_prayerGrid->setMaximumColumns(3);
    layout->addWidget(m_prayerGrid);
    layout->addStretch(1);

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
        const QString subtitle = trOpt(QStringLiteral("namaz.%1_subtitle").arg(key));
        const QString rakaats = trOpt(QStringLiteral("namaz.%1_rakaats").arg(key));
        const QString duration = trOpt(QStringLiteral("namaz.%1_duration").arg(key));
        const QString p1 = trOpt(QStringLiteral("namaz.%1_p1").arg(key));

        auto *card = new Ui::CardButton(m_prayerGrid);
        card->setObjectName(QStringLiteral("prayerCard"));
        card->setAccessibleName(name);
        card->setToolTip(tr("Открыть урок «%1»").arg(name));
        auto *body = card->body();
        body->setSpacing(2);

        auto *titleRow = new QHBoxLayout;
        titleRow->setSpacing(Ui::Metrics::smallSpacing());
        titleRow->addWidget(cardText(name, card,
                                     Ui::scaledFont(card->font(), 1.0, true)),
                            1);
        titleRow->addWidget(cardText(QStringLiteral("›"), card,
                                     Ui::scaledFont(card->font(), 1.25, true),
                                     true, Qt::AlignRight));
        body->addLayout(titleRow);

        if (!subtitle.isEmpty()) {
            body->addWidget(cardText(subtitle, card,
                                     Ui::scaledFont(card->font(), 0.9), true));
        }

        QStringList facts;
        if (!rakaats.isEmpty()) {
            facts << tr("%1: %2")
                         .arg(trKey(QStringLiteral("namaz.info_rakaat_label"),
                                    tr("Ракааты")),
                              rakaats);
        }
        if (!duration.isEmpty()) {
            facts << tr("%1: %2")
                         .arg(trKey(QStringLiteral("namaz.info_time_label"),
                                    tr("Время")),
                              duration);
        }
        if (!facts.isEmpty()) {
            body->addWidget(cardText(facts.join(QStringLiteral(" · ")), card,
                                     Ui::scaledFont(card->font(), 0.85)));
        }
        if (!p1.isEmpty()) {
            body->addWidget(cardText(
                p1.size() > 190 ? p1.left(190) + QStringLiteral("…") : p1,
                card, Ui::scaledFont(card->font(), 0.85), true));
        }
        body->addStretch(1);
        connect(card, &QPushButton::clicked, this,
                [this, key] { showPrayer(key); });
        m_prayerGrid->addWidget(card);
    }
}

void NamazView::buildStepPage() {
    m_stepPage = new QWidget;
    m_stepPage->setBackgroundRole(QPalette::Base);
    m_stepPage->setAutoFillBackground(true);
    auto *layout = new QVBoxLayout(m_stepPage);
    layout->setContentsMargins(Ui::Metrics::pageMargins());
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *top = new QHBoxLayout;
    m_stepBack = new QToolButton(m_stepPage);
    m_stepBack->setText(tr("Назад"));
    m_stepBack->setAutoRaise(true);
    m_stepBack->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_stepBack->setIcon(Ui::icon({QStringLiteral("go-previous")},
                                 style()->standardIcon(QStyle::SP_ArrowLeft)));
    top->addWidget(m_stepBack);
    top->addStretch(1);
    layout->addLayout(top);

    m_player = new StepPlayer(m_stepPage);
    layout->addWidget(m_player, 1);

    connect(m_stepBack, &QToolButton::clicked, this, &NamazView::prayersRequested);
    connect(m_player, &StepPlayer::done, this, &NamazView::prayersRequested);
}

void NamazView::buildPositionsPage() {
    auto *page = new Ui::ScrollPage;
    page->setObjectName(QStringLiteral("namazPositionsPage"));
    m_positionsPage = page;

    auto *layout = page->contentLayout();
    layout->addWidget(pageHeader(trKey(QStringLiteral("education.title_positions"),
                                      tr("Позы намаза")),
                                 trKey(QStringLiteral("education.item_2_message"))));

    auto *grid = new Ui::CardGrid(page->content());
    grid->setMinimumCardWidth(160);
    grid->setMaximumColumns(5);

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
        const QString name = trKey(QStringLiteral("education.pos_%1").arg(descKey),
                                   file);
        const QString description =
            trOpt(QStringLiteral("education.pos_%1_desc").arg(descKey));

        auto *card = new Ui::CardButton(page->content());
        card->setObjectName(QStringLiteral("positionCard"));
        card->setAccessibleName(name);
        auto *body = card->body();
        body->setSpacing(Ui::Metrics::smallSpacing());

        auto *image = new QLabel(card);
        image->setAlignment(Qt::AlignCenter);
        image->setAttribute(Qt::WA_TransparentForMouseEvents);
        const QPixmap source(QStringLiteral(":/assets/namaz/education/%1.png").arg(file));
        if (!source.isNull()) {
            image->setPixmap(source.scaled(QSize(160, 160), Qt::KeepAspectRatio,
                                           Qt::SmoothTransformation));
        }
        body->addWidget(image, 0, Qt::AlignHCenter);
        body->addWidget(cardText(name, card, Ui::scaledFont(card->font(), 1.0, true),
                                 false, Qt::AlignHCenter));
        connect(card, &QPushButton::clicked, this,
                [this, file, name, description] {
                    openPosition(file, name, description);
                });
        grid->addWidget(card);
    }
    layout->addWidget(grid);
    layout->addStretch(1);
}

void NamazView::buildAboutPage() {
    m_aboutPage = new QWidget;
    auto *layout = new QVBoxLayout(m_aboutPage);
    layout->setContentsMargins(0, 0, 0, 0);
    m_aboutStack = new QStackedWidget(m_aboutPage);
    layout->addWidget(m_aboutStack);

    m_aboutListPage = new Ui::ScrollPage;
    m_aboutListPage->setObjectName(QStringLiteral("namazAboutPage"));
    auto *listLayout = m_aboutListPage->contentLayout();
    listLayout->addWidget(pageHeader(
        trKey(QStringLiteral("education.item_1_title"), tr("Все о намазе")),
        trKey(QStringLiteral("education.item_1_message"))));

    const QJsonArray list =
        m_i18n.value(QStringLiteral("about_namaz")).toObject()
            .value(QStringLiteral("list")).toArray();
    for (int index = 0; index < list.size(); ++index) {
        const QJsonObject item = list.at(index).toObject();
        const QString title = valueOr(item, "title");
        const QString subtitle = valueOr(item, "subtitle");

        auto *card = new Ui::CardButton(m_aboutListPage->content());
        card->setObjectName(QStringLiteral("aboutItem"));
        card->setAccessibleName(title);
        card->setToolTip(tr("Открыть тему «%1»").arg(title));
        auto *body = card->body();
        auto *row = new QHBoxLayout;
        row->setSpacing(Ui::Metrics::mediumSpacing());
        auto *texts = new QVBoxLayout;
        texts->setSpacing(1);
        texts->addWidget(cardText(title, card,
                                  Ui::scaledFont(card->font(), 1.0, true)));
        if (!subtitle.isEmpty()) {
            texts->addWidget(cardText(subtitle, card,
                                      Ui::scaledFont(card->font(), 0.88), true));
        }
        row->addLayout(texts, 1);
        auto *chevron = cardText(QStringLiteral("›"), card,
                                 Ui::scaledFont(card->font(), 1.25, true), true,
                                 Qt::AlignRight);
        row->addWidget(chevron);
        body->addLayout(row);
        connect(card, &QPushButton::clicked, this,
                [this, index] { showAboutSection(index + 1); });
        listLayout->addWidget(card);
    }
    listLayout->addStretch(1);
    m_aboutStack->addWidget(m_aboutListPage);

    m_aboutDetailPage = new Ui::ScrollPage;
    m_aboutDetailPage->setObjectName(QStringLiteral("namazAboutDetailPage"));
    m_aboutDetailLayout = m_aboutDetailPage->contentLayout();
    m_aboutStack->addWidget(m_aboutDetailPage);
}

void NamazView::showPrayers() {
    m_stack->setCurrentWidget(m_prayersPage);
}

void NamazView::showPrayer(const QString &key) {
    const QVector<NamazStep> steps = resolveSteps(key);
    if (steps.isEmpty()) {
        return;
    }
    const QString fallbackName = valueOr(m_data.namazPrayer(key), "name", key);
    const QString name = trKey(QStringLiteral("namaz.%1_name").arg(key), fallbackName);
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
        const QString text = trOpt(QStringLiteral("taharat.") + QString::fromLatin1(key));
        if (!text.isEmpty()) {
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
        const QString text = trOpt(QStringLiteral("taharat.step_%1").arg(number));
        if (!text.isEmpty()) {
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
    rebuildAboutDetail(index);
    m_aboutStack->setCurrentIndex(1);
    m_stack->setCurrentWidget(m_aboutPage);
}

void NamazView::rebuildAboutDetail(int index) {
    Ui::clearLayout(m_aboutDetailLayout);

    auto *header = new QWidget(m_aboutDetailPage->content());
    auto *top = new QHBoxLayout(header);
    top->setContentsMargins(0, 0, 0, 0);
    auto *back = new QToolButton(header);
    back->setText(tr("Ко всем темам"));
    back->setAutoRaise(true);
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setIcon(Ui::icon({QStringLiteral("go-previous")},
                           style()->standardIcon(QStyle::SP_ArrowLeft)));
    connect(back, &QToolButton::clicked, this,
            [this] { m_aboutStack->setCurrentIndex(0); });
    top->addWidget(back);
    top->addStretch(1);
    m_aboutDetailLayout->addWidget(header);

    const QJsonArray sections =
        m_i18n.value(QStringLiteral("about_namaz")).toObject()
            .value(QStringLiteral("sections")).toArray();
    if (index < 1 || index > sections.size()) {
        m_aboutDetailLayout->addWidget(
            Ui::mutedLabel(tr("Раздел не найден."), m_aboutDetailPage->content()));
        return;
    }
    const QJsonObject section = sections.at(index - 1).toObject();
    auto *title = new QLabel(valueOr(section, "title"), m_aboutDetailPage->content());
    title->setFont(Ui::headingFont(2));
    title->setWordWrap(true);
    title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_aboutDetailLayout->addWidget(title);
    addAboutBlocks(m_aboutDetailLayout, section.value(QStringLiteral("blocks")).toArray(),
                   m_aboutDetailPage->content());
    m_aboutDetailLayout->addStretch(1);
    m_aboutDetailPage->verticalScrollBar()->setValue(0);
}

void NamazView::openPosition(const QString &file, const QString &name,
                             const QString &description) {
    const QString path = QStringLiteral(":/assets/namaz/education/%1.png").arg(file);
    auto *overlay = new PositionOverlay(name, description, path, window());
    overlay->openOverlay();
}

QString NamazView::trKey(const QString &key, const QString &fallback) const {
    return Ui::Text::i18n(m_i18n, key, fallback);
}

QString NamazView::trOpt(const QString &key) const {
    const QString value = Ui::Text::i18n(m_i18n, key, QString());
    return value == key ? QString() : value;
}
