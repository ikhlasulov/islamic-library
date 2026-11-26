#include "quran/QuranView.h"

#include "DataStore.h"
#include "reader/ReaderDelegates.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QListView>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

namespace {

constexpr int PAGE = 40;

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QStringList hintsFor(const QJsonObject &ayat, const QString &translation) {
    QString key;
    if (translation == QLatin1String("saadi")) {
        key = QStringLiteral("saadi_hints");
    } else if (translation == QLatin1String("abuadel")) {
        key = QStringLiteral("abuadel_hints");
    } else if (translation == QLatin1String("ibn_kasir")) {
        key = QStringLiteral("ibn_kasir_hints");
    }
    QStringList hints;
    if (key.isEmpty()) {
        return hints;
    }
    for (const QJsonValue &value : ayat.value(key).toArray()) {
        if (value.isString()) {
            hints.append(value.toString());
        }
    }
    return hints;
}

QToolButton *textButton(const QString &text, const QIcon &icon, QWidget *parent) {
    auto *button = new QToolButton(parent);
    button->setText(text);
    button->setIcon(icon);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setAutoRaise(true);
    button->setIconSize(QSize(16, 16));
    return button;
}

QWidget *detailBlock(const QString &title, const QString &text, bool arabic,
                     bool italic) {
    if (text.trimmed().isEmpty()) {
        return nullptr;
    }
    auto *card = new Ui::Card;
    auto *layout = card->body();
    layout->addWidget(Ui::captionLabel(title.toUpper(), card));
    if (arabic) {
        auto *label = Ui::arabicLabel(card);
        label->setFont(Ui::arabicFont(1.55));
        label->setText(text);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(label);
    } else {
        auto *label = Ui::bodyLabel(text, card);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (italic) {
            label->setFont(Ui::italicFont(0.95));
            label->setForegroundRole(QPalette::PlaceholderText);
        }
        layout->addWidget(label);
    }
    return card;
}

class AyatDetailOverlay : public Ui::Overlay {
public:
    AyatDetailOverlay(const QJsonObject &ayat, int suraNumber,
                      const QJsonObject &suraMeta, std::function<void()> onCopy,
                      QWidget *parent)
        : Overlay(parent) {
        setObjectName(QStringLiteral("detailOverlay"));
        setPreferredPanelSize(QSize(qMax(680, Ui::Metrics::readingWidth()), 680));

        auto *titleRow = new QHBoxLayout;
        titleRow->setSpacing(Ui::Metrics::smallSpacing());
        auto *title = new QLabel(
            tr("%1 · аят %2:%3")
                .arg(valueOr(suraMeta, "ru_name", tr("Сура %1").arg(suraNumber)))
                .arg(suraNumber)
                .arg(ayat.value(QStringLiteral("n")).toInt()),
            this);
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
        panelLayout()->addWidget(Ui::mutedLabel(tr("Все переводы и тафсир"), this));

        auto *topLine = new QFrame(this);
        topLine->setFrameShape(QFrame::HLine);
        topLine->setFrameShadow(QFrame::Sunken);
        panelLayout()->addWidget(topLine);

        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setBackgroundRole(QPalette::Base);
        scroll->viewport()->setBackgroundRole(QPalette::Base);
        scroll->viewport()->setAutoFillBackground(true);
        auto *content = new QWidget(scroll);
        content->setBackgroundRole(QPalette::Base);
        content->setAutoFillBackground(true);
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 0, 0);
        contentLayout->setSpacing(Ui::Metrics::mediumSpacing());

        auto addBlock = [contentLayout](const QString &blockTitle, const QString &text,
                                        bool arabic = false, bool italic = false) {
            if (QWidget *block = detailBlock(blockTitle, text, arabic, italic)) {
                contentLayout->addWidget(block);
            }
        };

        if (!valueOr(ayat, "ar").isEmpty()) {
            addBlock(tr("Арабский текст"), valueOr(ayat, "ar"), true);
        }
        if (!valueOr(ayat, "tr").isEmpty()) {
            addBlock(tr("Транслитерация"),
                     Ui::Text::stripHtml(valueOr(ayat, "tr")), false, true);
        }
        if (!valueOr(ayat, "kuliev").isEmpty()) {
            addBlock(tr("Перевод Эльмира Кулиева"),
                     Ui::Text::stripHtml(Ui::Text::cleanTranslation(
                         valueOr(ayat, "kuliev"))));
        }
        if (!valueOr(ayat, "abuadel").isEmpty()) {
            addBlock(tr("Перевод Абу Адель"),
                     Ui::Text::stripHtml(Ui::Text::cleanTranslation(
                         valueOr(ayat, "abuadel"))));
        }
        if (!valueOr(ayat, "saadi").isEmpty()) {
            addBlock(tr("Толкование ас-Саади"),
                     Ui::Text::stripHtml(Ui::Text::cleanTranslation(
                         valueOr(ayat, "saadi"))));
        }
        if (!valueOr(ayat, "ibn_kasir").isEmpty()) {
            addBlock(tr("Тафсир Ибн Касира"),
                     Ui::Text::stripHtml(Ui::Text::cleanTranslation(
                         valueOr(ayat, "ibn_kasir"))));
        }

        QStringList hints;
        for (const char *key : {"saadi_hints", "abuadel_hints", "ibn_kasir_hints"}) {
            for (const QJsonValue &hint : ayat.value(QLatin1String(key)).toArray()) {
                if (hint.isString()) {
                    hints.append(Ui::Text::stripHtml(hint.toString()));
                }
            }
            if (!hints.isEmpty()) {
                break;
            }
        }
        if (!hints.isEmpty()) {
            addBlock(tr("Подсказки / дополнения (%1)").arg(hints.size()),
                     hints.join(QStringLiteral("\n\n")));
        }

        auto *metaCard = new Ui::Card(content);
        auto *metaLayout = new QGridLayout;
        metaLayout->setContentsMargins(0, 0, 0, 0);
        metaLayout->setHorizontalSpacing(Ui::Metrics::largeSpacing());
        metaLayout->setVerticalSpacing(Ui::Metrics::smallSpacing());
        auto addMeta = [metaLayout, metaCard](int row, const QString &name,
                                             const QString &value) {
            metaLayout->addWidget(Ui::mutedLabel(name, metaCard), row, 0);
            auto *label = Ui::bodyLabel(value, metaCard);
            label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            metaLayout->addWidget(label, row, 1);
        };
        addMeta(0, tr("Сура"),
                tr("%1 (№ %2)")
                    .arg(valueOr(suraMeta, "ru_name", tr("Сура %1").arg(suraNumber)))
                    .arg(suraNumber));
        addMeta(1, tr("Аят"),
                QString::number(ayat.value(QStringLiteral("n")).toInt()));
        addMeta(2, tr("Тип"),
                valueOr(suraMeta, "type") == QLatin1String("meccan")
                    ? tr("мекканская")
                    : tr("мединская"));
        metaLayout->setColumnStretch(1, 1);
        metaCard->body()->addLayout(metaLayout);
        contentLayout->addWidget(metaCard);
        contentLayout->addStretch(1);
        scroll->setWidget(content);
        panelLayout()->addWidget(scroll, 1);

        auto *bottomLine = new QFrame(this);
        bottomLine->setFrameShape(QFrame::HLine);
        bottomLine->setFrameShadow(QFrame::Sunken);
        panelLayout()->addWidget(bottomLine);

        auto *actions = new QHBoxLayout;
        auto *back = new QPushButton(tr("Назад к суре"), this);
        back->setIcon(Ui::icon({QStringLiteral("go-previous")},
                               style()->standardIcon(QStyle::SP_ArrowLeft)));
        connect(back, &QPushButton::clicked, this, &Ui::Overlay::closeOverlay);
        actions->addWidget(back);
        actions->addStretch(1);
        auto *copy = new QPushButton(tr("Копировать"), this);
        copy->setIcon(Ui::icon({QStringLiteral("edit-copy")}));
        connect(copy, &QPushButton::clicked, this, [onCopy] {
            if (onCopy) {
                onCopy();
            }
        });
        actions->addWidget(copy);
        panelLayout()->addLayout(actions);
    }
};

} // namespace

QuranView::QuranView(DataStore &data, QWidget *parent)
    : QWidget(parent), m_data(data) {
    auto *root = new QVBoxLayout(this);
    const int side = qMax(16, Ui::Metrics::pageMargin() * 2);
    root->setContentsMargins(side, Ui::Metrics::pageMargin() + 4, side,
                             Ui::Metrics::smallSpacing());
    root->setSpacing(Ui::Metrics::mediumSpacing());

    buildHeader(root);

    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    root->addWidget(line);

    m_model = new Reader::Model(this);
    m_delegate = new Reader::AyatCardDelegate(this);
    m_list = new Reader::CardListView(this);
    m_list->setObjectName(QStringLiteral("quranReader"));
    m_list->setModel(m_model);
    m_list->setItemDelegate(m_delegate);
    m_list->setCardDelegate(m_delegate);
    m_list->setAccessibleName(tr("Аяты суры"));
    m_list->copyRequested = [this](const QModelIndex &index) { copyIndex(index); };
    m_list->detailRequested = [this](const QModelIndex &index) {
        openDetail(ayatByNumber(index.data(Reader::NumberRole).toInt()));
    };
    m_list->actionRequested = [this](const QModelIndex &index, Reader::Action action) {
        toggleRow(index, action);
    };

    m_listStack = new QStackedWidget(this);
    m_empty = new Ui::EmptyState(m_listStack);
    m_empty->setObjectName(QStringLiteral("quranEmpty"));
    m_empty->setMessage(tr("Ничего не найдено"),
                        tr("Измените запрос или очистите поиск."));
    m_empty->setAction(tr("Очистить поиск"),
                       Ui::icon({QStringLiteral("edit-clear")}));
    connect(m_empty, &Ui::EmptyState::actionTriggered, this, [this] {
        m_search->clear();
        m_search->setFocus();
    });
    m_listStack->addWidget(m_list);
    m_listStack->addWidget(m_empty);
    root->addWidget(m_listStack, 1);

    auto *footer = new QWidget(this);
    auto *footerLayout = new QVBoxLayout(footer);
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(Ui::Metrics::smallSpacing());

    auto *loadRow = new QHBoxLayout;
    loadRow->addStretch(1);
    m_loadMore = new QPushButton(footer);
    m_loadMore->setIcon(Ui::icon({QStringLiteral("view-more")},
                                 style()->standardIcon(QStyle::SP_ArrowDown)));
    loadRow->addWidget(m_loadMore);
    loadRow->addStretch(1);
    footerLayout->addLayout(loadRow);

    auto *bottom = new QHBoxLayout;
    m_bottomPrevious = new QPushButton(footer);
    m_bottomPrevious->setIcon(Ui::icon({QStringLiteral("go-previous")},
                                       style()->standardIcon(QStyle::SP_ArrowLeft)));
    m_bottomNext = new QPushButton(footer);
    m_bottomNext->setIcon(Ui::icon({QStringLiteral("go-next")},
                                   style()->standardIcon(QStyle::SP_ArrowRight)));
    bottom->addWidget(m_bottomPrevious);
    bottom->addStretch(1);
    bottom->addWidget(m_bottomNext);
    footerLayout->addLayout(bottom);
    root->addWidget(footer);

    connect(m_loadMore, &QPushButton::clicked, this, [this] {
        m_visibleCount += PAGE;
        const int start = m_model->totalRowCount();
        const int end = qMin(m_visibleCount, m_filtered.size());
        if (end > start) {
            m_model->appendRows(m_filtered.mid(start, end - start));
        }
        const int remaining = m_filtered.size() - end;
        m_loadMore->setVisible(remaining > 0);
        m_loadMore->setText(tr("Показать ещё (%1)").arg(qMin(PAGE, remaining)));
    });
    connect(m_bottomPrevious, &QPushButton::clicked, this,
            [this] { showSura(m_suraNumber - 1); });
    connect(m_bottomNext, &QPushButton::clicked, this,
            [this] { showSura(m_suraNumber + 1); });

    loadPreferences();
    rebuildModel(true);
}

void QuranView::buildHeader(QVBoxLayout *root) {
    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("quranHeader"));
    auto *layout = new QVBoxLayout(m_header);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::mediumSpacing());
    m_title = new QLabel(m_header);
    m_title->setFont(Ui::headingFont(2));
    m_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    heading->addWidget(m_title);

    m_arabicTitle = new QLabel(m_header);
    m_arabicTitle->setFont(Ui::arabicFont(1.8));
    m_arabicTitle->setForegroundRole(QPalette::PlaceholderText);
    m_arabicTitle->setLayoutDirection(Qt::RightToLeft);
    heading->addWidget(m_arabicTitle);
    heading->addStretch(1);

    m_previous = new QToolButton(m_header);
    m_previous->setIcon(Ui::icon({QStringLiteral("go-previous")},
                                 style()->standardIcon(QStyle::SP_ArrowLeft)));
    m_previous->setAutoRaise(true);
    m_previous->setToolTip(tr("Предыдущая сура"));
    m_previous->setAccessibleName(tr("Предыдущая сура"));
    heading->addWidget(m_previous);

    m_next = new QToolButton(m_header);
    m_next->setIcon(Ui::icon({QStringLiteral("go-next")},
                             style()->standardIcon(QStyle::SP_ArrowRight)));
    m_next->setAutoRaise(true);
    m_next->setToolTip(tr("Следующая сура"));
    m_next->setAccessibleName(tr("Следующая сура"));
    heading->addWidget(m_next);
    layout->addLayout(heading);

    m_metaLabel = Ui::mutedLabel({}, m_header);
    layout->addWidget(m_metaLabel);

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(Ui::Metrics::smallSpacing());
    m_translation = new QComboBox(m_header);
    m_translation->addItem(tr("Перевод Эльмира Кулиева"), QStringLiteral("kuliev"));
    m_translation->addItem(tr("Перевод Абу Адель"), QStringLiteral("abuadel"));
    m_translation->addItem(tr("Толкование ас-Саади"), QStringLiteral("saadi"));
    m_translation->addItem(tr("Тафсир Ибн Касира"), QStringLiteral("ibn_kasir"));
    m_translation->setAccessibleName(tr("Перевод"));
    m_translation->setMinimumWidth(Ui::Metrics::gridUnit() * 11);
    toolbar->addWidget(m_translation);

    m_search = new QLineEdit(m_header);
    m_search->setObjectName(QStringLiteral("quranSearch"));
    m_search->setPlaceholderText(tr("Найти аят…"));
    m_search->setClearButtonEnabled(true);
    m_search->setAccessibleName(tr("Поиск по аятам суры"));
    m_search->addAction(Ui::icon({QStringLiteral("edit-find")},
                                 style()->standardIcon(QStyle::SP_FileDialogContentsView)),
                        QLineEdit::LeadingPosition);
    m_search->setMinimumWidth(Ui::Metrics::gridUnit() * 9);
    toolbar->addWidget(m_search, 1);

    m_resultLabel = Ui::mutedLabel({}, m_header);
    m_resultLabel->setFont(Ui::scaledFont(m_resultLabel->font(), 0.9));
    m_resultLabel->setVisible(false);
    toolbar->addWidget(m_resultLabel);

    m_settings = new QToolButton(m_header);
    m_settings->setText(tr("Настройки чтения"));
    m_settings->setToolTip(tr("Настройки чтения"));
    m_settings->setIcon(Ui::icon({QStringLiteral("preferences-system")}));
    m_settings->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_settings->setAutoRaise(true);
    m_settings->setIconSize(QSize(16, 16));
    m_settings->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(m_settings);
    menu->addSection(tr("Показывать"));
    m_showArabic = menu->addAction(tr("Арабский текст"));
    m_showTranslit = menu->addAction(tr("Транслитерация"));
    m_showRussian = menu->addAction(tr("Перевод"));
    m_showHints = menu->addAction(tr("Подсказки"));
    m_bigWords = menu->addAction(tr("Крупный текст"));
    for (QAction *action : {m_showArabic, m_showTranslit, m_showRussian,
                            m_showHints, m_bigWords}) {
        action->setCheckable(true);
    }
    m_settings->setMenu(menu);
    toolbar->addWidget(m_settings);
    layout->addLayout(toolbar);

    root->addWidget(m_header);

    connect(m_previous, &QToolButton::clicked, this,
            [this] { showSura(m_suraNumber - 1); });
    connect(m_next, &QToolButton::clicked, this,
            [this] { showSura(m_suraNumber + 1); });
    connect(m_translation, &QComboBox::currentIndexChanged, this,
            [this](int index) {
                setTranslation(m_translation->itemData(index).toString());
            });
    connect(m_search, &QLineEdit::textChanged, this,
            [this] { rebuildModel(true); });

    auto bind = [this](QAction *action, const char *key, bool ReaderOptions::*member) {
        connect(action, &QAction::toggled, this, [this, key, member](bool checked) {
            m_data.setPref(QString::fromLatin1(key), checked);
            m_options.*member = checked;
            rebuildModel(true);
        });
    };
    bind(m_showArabic, "qo_show_ar", &ReaderOptions::showArabic);
    bind(m_showTranslit, "qo_show_tr", &ReaderOptions::showTransliteration);
    bind(m_showRussian, "qo_show_ru", &ReaderOptions::showTranslation);
    bind(m_showHints, "qo_h", &ReaderOptions::showHints);
    bind(m_bigWords, "qo_bw", &ReaderOptions::bigWords);
}

void QuranView::loadPreferences() {
    m_translationId = m_data.pref(QStringLiteral("qo_translate"), QStringLiteral("saadi"));
    if (m_translationId != QLatin1String("kuliev")
        && m_translationId != QLatin1String("abuadel")
        && m_translationId != QLatin1String("saadi")
        && m_translationId != QLatin1String("ibn_kasir")) {
        m_translationId = QStringLiteral("saadi");
    }
    const int index = m_translation->findData(m_translationId);
    if (index >= 0 && index != m_translation->currentIndex()) {
        const QSignalBlocker blocker(m_translation);
        m_translation->setCurrentIndex(index);
    }

    m_options.showArabic = m_data.boolPref(QStringLiteral("qo_show_ar"), true);
    m_options.showTransliteration = m_data.boolPref(QStringLiteral("qo_show_tr"), false);
    m_options.showTranslation = m_data.boolPref(QStringLiteral("qo_show_ru"), true);
    m_options.showHints = m_data.boolPref(QStringLiteral("qo_h"), true);
    m_options.bigWords = m_data.boolPref(QStringLiteral("qo_bw"), false);

    for (const auto &[action, checked] :
         std::initializer_list<std::pair<QAction *, bool>>{
             {m_showArabic, m_options.showArabic},
             {m_showTranslit, m_options.showTransliteration},
             {m_showRussian, m_options.showTranslation},
             {m_showHints, m_options.showHints},
             {m_bigWords, m_options.bigWords}}) {
        const QSignalBlocker blocker(action);
        action->setChecked(checked);
    }
}

void QuranView::showSura(int number) {
    number = qBound(1, number, 114);
    if (number == m_suraNumber && !m_ayats.isEmpty()) {
        m_list->scrollToTop();
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_suraNumber = number;
    m_sura = m_data.sura(number);
    m_meta = {};
    for (const QJsonValue &value : m_data.quranMeta()) {
        if (value.toObject().value(QStringLiteral("n")).toInt() == number) {
            m_meta = value.toObject();
            break;
        }
    }

    m_ayats.clear();
    for (const QJsonValue &value : m_sura.value(QStringLiteral("ayats")).toArray()) {
        m_ayats.append(value.toObject());
    }

    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    updateHeader();
    rebuildModel(true);
    QApplication::restoreOverrideCursor();
    emit suraChanged(number);
}

QString QuranView::referenceText(int number) const {
    return QStringLiteral("%1:%2").arg(m_suraNumber).arg(number);
}

void QuranView::updateHeader() {
    m_title->setText(valueOr(m_meta, "ru_name", tr("Сура %1").arg(m_suraNumber)));
    const QString arabic = valueOr(m_meta, "ar_name");
    m_arabicTitle->setText(arabic);
    m_arabicTitle->setVisible(!arabic.isEmpty());

    const int ayats = m_meta.value(QStringLiteral("ayats")).toInt();
    const QString type = valueOr(m_meta, "type") == QLatin1String("meccan")
                             ? tr("мекканская")
                             : tr("мединская");
    m_metaLabel->setText(tr("Сура %1 · %2 · %3 %4")
                             .arg(m_suraNumber)
                             .arg(type)
                             .arg(Ui::Text::number(ayats))
                             .arg(Ui::Text::plural(ayats, tr("аят"), tr("аята"),
                                                   tr("аятов"))));
    m_previous->setVisible(m_suraNumber > 1);
    m_next->setVisible(m_suraNumber < 114);
}

Reader::Row QuranView::makeRow(const QJsonObject &ayat, int index) const {
    Reader::Row row;
    row.kind = Reader::AyatKind;
    row.number = ayat.value(QStringLiteral("n")).toInt(index + 1);
    row.reference = referenceText(row.number);
    row.referenceLabel = row.reference;
    row.arabic = valueOr(ayat, "ar");
    row.transliteration = valueOr(ayat, "tr");
    row.translation = Ui::Text::stripHtml(
        Ui::Text::cleanTranslation(ayat.value(m_translationId).toString()));
    for (const QString &hint : hintsFor(ayat, m_translationId)) {
        row.hints.append(Ui::Text::stripHtml(hint));
    }
    row.tafsir = m_translationId == QLatin1String("ibn_kasir");
    row.inlineHints = m_translationId == QLatin1String("abuadel");

    QStringList fields;
    fields << row.reference;
    if (m_options.showArabic) {
        fields << row.arabic;
    }
    if (m_options.showTransliteration) {
        fields << Ui::Text::stripHtml(row.transliteration);
    }
    if (m_options.showTranslation) {
        fields << row.translation;
    }
    row.searchText = fields.join(QLatin1Char(' '));
    return row;
}

void QuranView::rebuildModel(bool resetVisible) {
    const QString query = m_search->text().trimmed();
    const QString lower = query.toCaseFolded();
    const int previousScroll = m_list->verticalScrollBar()->value();

    m_filtered.clear();
    for (int index = 0; index < m_ayats.size(); ++index) {
        Reader::Row row = makeRow(m_ayats.at(index), index);
        if (query.isEmpty() || row.searchText.toCaseFolded().contains(lower)) {
            m_filtered.append(row);
        }
    }

    if (resetVisible || m_visibleCount < PAGE) {
        m_visibleCount = PAGE;
    }
    const int shown = qMin(m_visibleCount, m_filtered.size());

    m_delegate->setOptions(m_options);
    m_model->setRows(m_filtered.mid(0, shown));
    if (!query.isEmpty() && m_filtered.isEmpty()) {
        m_listStack->setCurrentWidget(m_empty);
    } else {
        m_listStack->setCurrentWidget(m_list);
    }
    if (resetVisible) {
        m_list->scrollToTop();
    } else {
        m_list->verticalScrollBar()->setValue(previousScroll);
    }

    const int remaining = m_filtered.size() - shown;
    m_loadMore->setVisible(remaining > 0);
    m_loadMore->setText(tr("Показать ещё (%1)").arg(qMin(PAGE, remaining)));

    updateResultLabel();
    updateBar();
}

void QuranView::updateResultLabel() {
    const QString query = m_search->text().trimmed();
    if (query.isEmpty()) {
        m_resultLabel->setVisible(false);
        return;
    }
    m_resultLabel->setVisible(true);
    if (m_filtered.size() == m_ayats.size()) {
        m_resultLabel->setText(tr("Аятов: %1").arg(
            Ui::Text::number(m_filtered.size())));
    } else {
        m_resultLabel->setText(tr("Найдено: %1 из %2")
                                   .arg(Ui::Text::number(m_filtered.size()))
                                   .arg(Ui::Text::number(m_ayats.size())));
    }
}

void QuranView::updateBar() {
    m_bottomPrevious->setVisible(m_suraNumber > 1);
    m_bottomNext->setVisible(m_suraNumber < 114);
    m_bottomPrevious->setText(tr("Предыдущая сура"));
    m_bottomNext->setText(tr("Следующая сура"));
}

void QuranView::setTranslation(const QString &id) {
    if (id.isEmpty() || id == m_translationId) {
        return;
    }
    m_translationId = id;
    m_data.setPref(QStringLiteral("qo_translate"), id);
    const int scroll = m_list->verticalScrollBar()->value();
    rebuildModel(false);
    m_list->verticalScrollBar()->setValue(scroll);
}

QJsonObject QuranView::ayatByNumber(int number) const {
    for (const QJsonObject &ayat : m_ayats) {
        if (ayat.value(QStringLiteral("n")).toInt() == number) {
            return ayat;
        }
    }
    return {};
}

void QuranView::openDetail(const QJsonObject &ayat) {
    if (ayat.isEmpty()) {
        return;
    }
    auto *overlay = new AyatDetailOverlay(ayat, m_suraNumber, m_meta,
                                          [this, ayat] {
                                              Reader::Row row;
                                              row.kind = Reader::AyatKind;
                                              row.number = ayat.value(QStringLiteral("n")).toInt();
                                              row.arabic = valueOr(ayat, "ar");
                                              row.transliteration = valueOr(ayat, "tr");
                                              row.translation = Ui::Text::stripHtml(
                                                  Ui::Text::cleanTranslation(
                                                      ayat.value(m_translationId).toString()));
                                              copyRow(row);
                                          },
                                          window());
    overlay->openOverlay();
}

void QuranView::copyIndex(const QModelIndex &index) {
    if (!index.isValid()) {
        return;
    }
    copyRow(m_model->row(index.row()));
}

void QuranView::copyRow(const Reader::Row &row) {
    QStringList parts;
    if (!row.arabic.isEmpty()) {
        parts << row.arabic;
    }
    if (m_options.showTransliteration) {
        const QString translit = Ui::Text::stripHtml(row.transliteration);
        if (!translit.isEmpty()) {
            parts << translit;
        }
    }
    if (m_options.showTranslation && !row.translation.isEmpty()) {
        parts << row.translation;
    }
    QApplication::clipboard()->setText(parts.join(QLatin1Char('\n')));
    emit statusMessage(tr("Текст скопирован"));
}

void QuranView::toggleRow(const QModelIndex &index, Reader::Action action) {
    if (!index.isValid()) {
        return;
    }
    const int row = index.row();
    if (action == Reader::Action::ToggleTafsir) {
        m_model->setExpandedTafsir(row, !index.data(Reader::ExpandedTafsirRole).toBool());
    } else if (action == Reader::Action::ToggleHints) {
        m_model->setExpandedHints(row, !index.data(Reader::ExpandedHintsRole).toBool());
    } else {
        return;
    }
    m_delegate->clearCache();
    m_list->relayoutItems();
    m_list->update(index);
}

void QuranView::focusSearch() {
    m_search->setFocus();
    m_search->selectAll();
}
