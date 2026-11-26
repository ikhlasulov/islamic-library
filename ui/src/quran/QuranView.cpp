#include "quran/QuranView.h"

#include "DataStore.h"
#include "reader/ReaderDetailPage.h"
#include "reader/ReaderModel.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFontInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

namespace {

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QToolButton *arrowButton(const QIcon &icon, const QString &tooltip, QWidget *parent) {
    auto *button = new QToolButton(parent);
    button->setIcon(icon);
    button->setToolTip(tooltip);
    button->setAccessibleName(tooltip);
    button->setAutoRaise(true);
    return button;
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

QString block(const QString &title, const QString &text, bool arabic = false,
              bool italic = false) {
    if (text.trimmed().isEmpty()) {
        return {};
    }
    const qreal base = QFontInfo(QApplication::font()).pointSizeF() > 0
                           ? QFontInfo(QApplication::font()).pointSizeF()
                           : 10.0;
    QString body;
    if (arabic) {
        const QString family = Ui::arabicFont().family().toHtmlEscaped();
        body = QStringLiteral("<p align=\"right\" dir=\"rtl\" "
                              "style=\"font-family:'%1'; font-size:%2pt\">%3</p>")
                   .arg(family, QString::number(base * 1.6, 'f', 1),
                        text.toHtmlEscaped().replace(QLatin1Char('\n'),
                                                     QStringLiteral("<br>")));
    } else {
        body = QStringLiteral("<p%1>%2</p>")
                   .arg(italic ? QStringLiteral(" style=\"font-style:italic\"") : QString(),
                        Ui::Text::escapedMultiline(text));
    }
    return QStringLiteral("<h3>%1</h3>%2").arg(title.toHtmlEscaped(), body);
}

} // namespace

QuranView::QuranView(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(Ui::Metrics::pageMargins());
    layout->setSpacing(Ui::Metrics::mediumSpacing());

    m_header = new QWidget(this);
    auto *headerLayout = new QVBoxLayout(m_header);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(Ui::Metrics::mediumSpacing());
    buildHeader(headerLayout);
    layout->addWidget(m_header);
    buildPages(layout);

    loadPreferences();
    showSura(1);
}

void QuranView::buildHeader(QVBoxLayout *layout) {
    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::mediumSpacing());

    m_title = new QLabel(this);
    m_title->setFont(Ui::headingFont(1));
    m_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    heading->addWidget(m_title);

    m_arabicTitle = new QLabel(this);
    m_arabicTitle->setFont(Ui::arabicFont(1.8));
    m_arabicTitle->setForegroundRole(QPalette::PlaceholderText);
    m_arabicTitle->setLayoutDirection(Qt::RightToLeft);
    heading->addWidget(m_arabicTitle);

    heading->addStretch(1);

    m_previous = arrowButton(Ui::icon({QStringLiteral("go-previous")},
                                      QApplication::style()->standardIcon(QStyle::SP_ArrowLeft)),
                             tr("Предыдущая сура"), this);
    m_next = arrowButton(Ui::icon({QStringLiteral("go-next")},
                                  QApplication::style()->standardIcon(QStyle::SP_ArrowRight)),
                         tr("Следующая сура"), this);
    heading->addWidget(m_previous);
    heading->addWidget(m_next);
    layout->addLayout(heading);

    m_metaLabel = Ui::mutedLabel({}, this);
    layout->addWidget(m_metaLabel);

    auto *controls = new QHBoxLayout;
    controls->setSpacing(Ui::Metrics::mediumSpacing());

    auto *translationLabel = new QLabel(tr("Перевод:"), this);
    controls->addWidget(translationLabel);

    m_translation = new QComboBox(this);
    m_translation->addItem(tr("Кулиев"), QStringLiteral("kuliev"));
    m_translation->addItem(tr("Абу Адель"), QStringLiteral("abuadel"));
    m_translation->addItem(tr("ас-Саади (толкование)"), QStringLiteral("saadi"));
    m_translation->addItem(tr("Ибн Касир (тафсир)"), QStringLiteral("ibn_kasir"));
    m_translation->setAccessibleName(tr("Перевод или толкование"));
    translationLabel->setBuddy(m_translation);
    controls->addWidget(m_translation);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Поиск аята"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(Ui::Metrics::gridUnit() * 12);
    m_search->setAccessibleName(tr("Поиск по аятам суры"));
    controls->addWidget(m_search, 1);

    m_settings = new QToolButton(this);
    m_settings->setText(tr("Настройки чтения"));
    m_settings->setAccessibleName(tr("Настройки чтения"));
    m_settings->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_settings->setIcon(Ui::icon({QStringLiteral("preferences-system")}));
    m_settings->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(m_settings);
    m_showArabic = menu->addAction(Ui::icon({QStringLiteral("format-text-direction-rtl")}),
                                   tr("Арабский текст"));
    m_showTranslit = menu->addAction(Ui::icon({QStringLiteral("format-text-italic")}),
                                     tr("Транслитерация"));
    m_showRussian = menu->addAction(Ui::icon({QStringLiteral("format-text-bold")}),
                                    tr("Перевод"));
    m_showHints = menu->addAction(Ui::icon({QStringLiteral("help-hint")}),
                                  tr("Подсказки"));
    m_bigWords = menu->addAction(Ui::icon({QStringLiteral("format-font-size-more")}),
                                 tr("Крупный текст"));
    for (QAction *action : {m_showArabic, m_showTranslit, m_showRussian,
                            m_showHints, m_bigWords}) {
        action->setCheckable(true);
    }
    m_settings->setMenu(menu);
    controls->addWidget(m_settings);
    layout->addLayout(controls);

    m_resultLabel = Ui::mutedLabel({}, this);
    m_resultLabel->setFont(Ui::scaledFont(m_resultLabel->font(), 0.88));
    m_resultLabel->setVisible(false);
    layout->addWidget(m_resultLabel);

    connect(m_previous, &QToolButton::clicked, this,
            [this] { showSura(m_suraNumber - 1); });
    connect(m_next, &QToolButton::clicked, this,
            [this] { showSura(m_suraNumber + 1); });
    connect(m_translation, &QComboBox::currentIndexChanged, this,
            [this](int index) {
                setTranslation(m_translation->itemData(index).toString());
            });
    connect(m_search, &QLineEdit::textChanged, this,
            [this] { applyFilter(true); });

    auto bind = [this](QAction *action, const char *key) {
        connect(action, &QAction::toggled, this, [this, key](bool checked) {
            m_data.setPref(QString::fromLatin1(key), checked);
            loadPreferences();
            rebuildRows();
        });
    };
    bind(m_showArabic, "qo_show_ar");
    bind(m_showTranslit, "qo_show_tr");
    bind(m_showRussian, "qo_show_ru");
    bind(m_showHints, "qo_h");
    bind(m_bigWords, "qo_bw");
}

void QuranView::buildPages(QVBoxLayout *layout) {
    m_pages = new QStackedWidget(this);
    layout->addWidget(m_pages, 1);

    auto *readerPage = new QWidget(m_pages);
    auto *readerLayout = new QVBoxLayout(readerPage);
    readerLayout->setContentsMargins(0, 0, 0, 0);
    readerLayout->setSpacing(0);

    m_readerStack = new QStackedWidget(readerPage);
    readerLayout->addWidget(m_readerStack, 1);

    m_list = new QListView(m_readerStack);
    m_list->setObjectName(QStringLiteral("quranReader"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setUniformItemSizes(false);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setAccessibleName(tr("Аяты суры"));
    m_readerStack->addWidget(m_list);

    m_empty = new Ui::EmptyState(m_readerStack);
    m_empty->setObjectName(QStringLiteral("quranEmpty"));
    m_readerStack->addWidget(m_empty);
    connect(m_empty, &Ui::EmptyState::actionTriggered, this, [this] {
        m_search->clear();
        m_search->setFocus();
    });

    m_model = new Reader::Model(this);
    m_proxy = new Reader::Filter(this);
    m_proxy->setSourceModel(m_model);
    m_delegate = new ReaderDelegate(this);
    m_list->setModel(m_proxy);
    m_list->setItemDelegate(m_delegate);

    connect(m_list, &QListView::clicked, this, &QuranView::openDetail);
    connect(m_list, &QListView::activated, this, &QuranView::openDetail);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &position) {
                const QModelIndex index = m_list->indexAt(position);
                if (!index.isValid()) {
                    return;
                }
                m_list->setCurrentIndex(index);
                auto *menu = new QMenu(this);
                auto *open = menu->addAction(Ui::icon({QStringLiteral("document-preview")}),
                                             tr("Открыть"));
                auto *copy = menu->addAction(Ui::icon({QStringLiteral("edit-copy")}),
                                             tr("Копировать"));
                connect(open, &QAction::triggered, this, [this, index] { openDetail(index); });
                connect(copy, &QAction::triggered, this, [this, index] { copyCurrentAyat(); });
                menu->popup(m_list->viewport()->mapToGlobal(position));
                menu->setAttribute(Qt::WA_DeleteOnClose);
            });

    m_pages->addWidget(readerPage);

    m_detail = new ReaderDetailPage(m_pages);
    m_detail->setObjectName(QStringLiteral("quranDetail"));
    m_detail->setBackText(tr("К аятам"));
    connect(m_detail, &ReaderDetailPage::backRequested, this, [this] {
        m_header->setVisible(true);
        m_pages->setCurrentIndex(0);
    });
    connect(m_detail, &ReaderDetailPage::copyRequested, this,
            &QuranView::copyCurrentAyat);
    m_pages->addWidget(m_detail);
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

    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    updateHeader();
    rebuildRows();
    applyFilter(true);
    m_header->setVisible(true);
    m_pages->setCurrentIndex(0);
    QApplication::restoreOverrideCursor();
    emit suraChanged(number);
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
                             .arg(Ui::Text::plural(ayats, tr("аят"), tr("аята"), tr("аятов"))));
    m_previous->setEnabled(m_suraNumber > 1);
    m_next->setEnabled(m_suraNumber < 114);
}

void QuranView::rebuildRows() {
    m_delegate->setOptions(m_options);
    QVector<Reader::Row> rows;
    const QJsonArray ayats = m_sura.value(QStringLiteral("ayats")).toArray();
    rows.reserve(ayats.size());
    for (const QJsonValue &value : ayats) {
        const QJsonObject ayat = value.toObject();
        Reader::Row row;
        row.number = ayat.value(QStringLiteral("n")).toInt();
        row.reference = QStringLiteral("%1:%2").arg(m_suraNumber).arg(row.number);
        row.arabic = valueOr(ayat, "ar");
        row.transliteration = valueOr(ayat, "tr");
        row.translation = Ui::Text::stripHtml(
            Ui::Text::cleanTranslation(ayat.value(m_translationId).toString()));
        row.hints = hintsFor(ayat, m_translationId);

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
        rows.append(row);
    }
    m_delegate->clearCache();
    m_model->setRows(rows);
    applyFilter(false);
}

void QuranView::applyFilter(bool resetScroll) {
    m_proxy->setQuery(m_search->text());
    const QString query = m_search->text().trimmed();
    const int total = m_model->rowCount();
    const int filtered = m_proxy->rowCount();

    if (query.isEmpty()) {
        m_resultLabel->setVisible(false);
    } else {
        m_resultLabel->setVisible(true);
        if (filtered == total) {
            m_resultLabel->setText(tr("Аятов: %1").arg(filtered));
        } else {
            m_resultLabel->setText(tr("Найдено: %1 из %2").arg(filtered).arg(total));
        }
    }

    const bool empty = !query.isEmpty() && filtered == 0;
    if (empty) {
        m_empty->setMessage(tr("Ничего не найдено"),
                            tr("Измените запрос или очистите поиск."));
        m_empty->setAction(tr("Очистить поиск"), Ui::icon({QStringLiteral("edit-clear")}));
    }
    m_readerStack->setCurrentWidget(empty ? static_cast<QWidget *>(m_empty)
                                          : static_cast<QWidget *>(m_list));
    if (resetScroll && !empty) {
        m_list->scrollToTop();
    }
}

void QuranView::setTranslation(const QString &id) {
    if (id.isEmpty() || id == m_translationId) {
        return;
    }
    m_translationId = id;
    m_data.setPref(QStringLiteral("qo_translate"), id);
    rebuildRows();
    applyFilter(false);
}

QJsonObject QuranView::ayatByNumber(int number) const {
    for (const QJsonValue &value : m_sura.value(QStringLiteral("ayats")).toArray()) {
        const QJsonObject ayat = value.toObject();
        if (ayat.value(QStringLiteral("n")).toInt() == number) {
            return ayat;
        }
    }
    return {};
}

void QuranView::openDetail(const QModelIndex &proxyIndex) {
    if (!proxyIndex.isValid()) {
        return;
    }
    const QModelIndex source = m_proxy->mapToSource(proxyIndex);
    const int number = source.data(Reader::NumberRole).toInt();
    const QJsonObject ayat = ayatByNumber(number);
    if (ayat.isEmpty()) {
        return;
    }
    m_detailAyat = ayat;
    m_detail->setContent(
        tr("Аят %1:%2").arg(m_suraNumber).arg(number),
        valueOr(m_meta, "ru_name"),
        detailHtml(ayat, m_suraNumber, m_meta));
    m_header->setVisible(false);
    m_pages->setCurrentWidget(m_detail);
    m_detail->focusBack();
}

void QuranView::copyCurrentAyat() {
    if (!m_detailAyat.isEmpty()) {
        copyAyat(m_detailAyat);
        return;
    }
    const QModelIndex index = m_list->currentIndex();
    if (index.isValid()) {
        const QModelIndex source = m_proxy->mapToSource(index);
        copyAyat(ayatByNumber(source.data(Reader::NumberRole).toInt()));
    }
}

void QuranView::copyAyat(const QJsonObject &ayat) {
    if (ayat.isEmpty()) {
        return;
    }
    QStringList parts;
    if (m_options.showArabic) {
        parts << valueOr(ayat, "ar");
    }
    if (m_options.showTransliteration) {
        parts << Ui::Text::stripHtml(valueOr(ayat, "tr"));
    }
    if (m_options.showTranslation) {
        parts << Ui::Text::cleanTranslation(ayat.value(m_translationId).toString());
    }
    parts.removeAll(QString());
    QApplication::clipboard()->setText(parts.join(QLatin1Char('\n')));
    emit statusMessage(tr("Текст скопирован"));
}

QString QuranView::detailHtml(const QJsonObject &ayat, int suraNumber,
                              const QJsonObject &suraMeta) const {
    const int number = ayat.value(QStringLiteral("n")).toInt();
    QString html = QStringLiteral("<html><body>");
    html += block(tr("Арабский текст"), valueOr(ayat, "ar"), true);
    const QString translit = Ui::Text::translitHtml(valueOr(ayat, "tr"));
    if (!translit.isEmpty()) {
        html += QStringLiteral("<h3>%1</h3><p><i>%2</i></p>")
                    .arg(tr("Транслитерация").toHtmlEscaped(), translit);
    }
    html += block(tr("Перевод Эльмира Кулиева"),
                  Ui::Text::stripHtml(Ui::Text::cleanTranslation(valueOr(ayat, "kuliev"))));
    html += block(tr("Перевод Абу Адель"),
                  Ui::Text::stripHtml(Ui::Text::cleanTranslation(valueOr(ayat, "abuadel"))));
    html += block(tr("Толкование ас-Саади"),
                  Ui::Text::stripHtml(Ui::Text::cleanTranslation(valueOr(ayat, "saadi"))));
    html += block(tr("Тафсир Ибн Касира"),
                  Ui::Text::stripHtml(Ui::Text::cleanTranslation(valueOr(ayat, "ibn_kasir"))));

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
        html += block(tr("Подсказки / дополнения (%1)").arg(hints.size()),
                      hints.join(QStringLiteral("\n\n")));
    }

    html += QStringLiteral(
        "<h3>Сведения</h3><table cellpadding=\"4\">"
        "<tr><td>Сура</td><td>%1 (№ %2)</td></tr>"
        "<tr><td>Аят</td><td>%3</td></tr>"
        "<tr><td>Тип</td><td>%4</td></tr>"
        "</table>")
                .arg(valueOr(suraMeta, "ru_name").toHtmlEscaped())
                .arg(suraNumber)
                .arg(number)
                .arg(valueOr(suraMeta, "type") == QLatin1String("meccan")
                         ? tr("мекканская")
                         : tr("мединская"));
    html += QStringLiteral("</body></html>");
    return html;
}

void QuranView::focusSearch() {
    if (m_pages->currentWidget() == m_detail) {
        m_header->setVisible(true);
        m_pages->setCurrentIndex(0);
    }
    m_search->setFocus();
    m_search->selectAll();
}
