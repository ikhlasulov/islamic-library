#include "hadith/HadithView.h"

#include "DataStore.h"
#include "reader/ReaderDelegates.h"

#include <QApplication>
#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int PAGE = 35;
constexpr int SEARCH_CAP = 1000;

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QLabel *cardLabel(const QString &text, QWidget *parent, const QFont &font,
                  bool muted = false, bool wrap = true) {
    auto *label = new QLabel(text, parent);
    label->setFont(font);
    label->setWordWrap(wrap);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::NoTextInteraction);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    if (muted) {
        label->setForegroundRole(QPalette::PlaceholderText);
    }
    return label;
}

QString referenceLabel(const QJsonObject &row) {
    const int number = row.value(QStringLiteral("n")).toInt();
    const QJsonValue book = row.value(QStringLiteral("book"));
    const QJsonValue reference = row.value(QStringLiteral("ref"));
    if (book.isNull() || book.isUndefined()) {
        return QObject::tr("№ %1").arg(number);
    }
    const QString bookLabel = book.toInt() == 0
                                  ? QObject::tr("Введение")
                                  : QObject::tr("Книга %1").arg(book.toInt());
    const QString refLabel =
        reference.isNull() || reference.isUndefined()
            ? QString::number(number)
            : (reference.isDouble() ? QString::number(reference.toInt())
                                    : reference.toString());
    return QStringLiteral("%1 · № %2").arg(bookLabel, refLabel);
}

QWidget *detailBlock(const QString &title, const QString &text, bool arabic) {
    auto *card = new Ui::Card;
    auto *layout = card->body();
    layout->addWidget(Ui::captionLabel(title.toUpper(), card));
    if (arabic) {
        auto *label = Ui::arabicLabel(card);
        label->setFont(Ui::arabicFont(1.4));
        label->setText(text);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(label);
    } else {
        auto *label = Ui::bodyLabel(text, card);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(label);
    }
    return card;
}

class HadithDetailOverlay : public Ui::Overlay {
public:
    HadithDetailOverlay(const QJsonObject &row, const QString &collectionName,
                        QWidget *parent)
        : Overlay(parent) {
        setObjectName(QStringLiteral("detailOverlay"));
        setPreferredPanelSize(QSize(qMax(680, Ui::Metrics::readingWidth()), 660));

        auto *titleRow = new QHBoxLayout;
        titleRow->setSpacing(Ui::Metrics::smallSpacing());
        auto *title = new QLabel(
            tr("%1 · хадис № %2")
                .arg(collectionName)
                .arg(row.value(QStringLiteral("n")).toInt()),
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
        panelLayout()->addWidget(
            Ui::mutedLabel(tr("Полный текст и сведения о нумерации"), this));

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

        const QString arabic = valueOr(row, "ar");
        const QString russian = Ui::Text::stripHtml(valueOr(row, "ru"));
        if (!arabic.trimmed().isEmpty()) {
            contentLayout->addWidget(detailBlock(tr("Арабский текст"), arabic, true));
        }
        if (!russian.trimmed().isEmpty()) {
            contentLayout->addWidget(detailBlock(tr("Русский перевод"), russian, false));
        }
        if (arabic.trimmed().isEmpty() && russian.trimmed().isEmpty()) {
            auto *note = Ui::mutedLabel(
                tr("Эта запись присутствует в нумерации сборника, но основной "
                   "текст не передан в источнике данных (вероятно, служебная "
                   "или ссылочная запись)."),
                content);
            note->setFont(Ui::italicFont(0.95));
            contentLayout->addWidget(note);
        }

        auto *metaCard = new Ui::Card(content);
        auto *metaLayout = new QGridLayout;
        metaLayout->setContentsMargins(0, 0, 0, 0);
        metaLayout->setHorizontalSpacing(Ui::Metrics::largeSpacing());
        metaLayout->setVerticalSpacing(Ui::Metrics::smallSpacing());
        auto addMeta = [metaLayout, metaCard](int metaRow, const QString &name,
                                             const QString &value) {
            metaLayout->addWidget(Ui::mutedLabel(name, metaCard), metaRow, 0);
            auto *label = Ui::bodyLabel(value, metaCard);
            label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            metaLayout->addWidget(label, metaRow, 1);
        };
        int metaRow = 0;
        addMeta(metaRow++, tr("Сборник"), collectionName);
        addMeta(metaRow++, tr("Номер хадиса"),
                QString::number(row.value(QStringLiteral("n")).toInt()));
        const QJsonValue book = row.value(QStringLiteral("book"));
        if (!book.isNull() && !book.isUndefined()) {
            addMeta(metaRow++, tr("Книга / глава"),
                    book.toInt() == 0 ? tr("Введение (книга 0)")
                                      : QString::number(book.toInt()));
        }
        const QJsonValue reference = row.value(QStringLiteral("ref"));
        if (!reference.isNull() && !reference.isUndefined()) {
            addMeta(metaRow++, tr("Номер в ссылке источника"),
                    reference.isDouble() ? QString::number(reference.toInt())
                                         : reference.toString());
        }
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
        actions->addStretch(1);
        auto *closeButton = new QPushButton(tr("Закрыть"), this);
        closeButton->setIcon(Ui::icon({QStringLiteral("dialog-ok")}));
        connect(closeButton, &QPushButton::clicked, this, &Ui::Overlay::closeOverlay);
        actions->addWidget(closeButton);
        panelLayout()->addLayout(actions);
    }
};

} // namespace

HadithView::HadithView(DataStore &data, QWidget *parent)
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

    m_contentStack = new QStackedWidget(this);
    root->addWidget(m_contentStack, 1);
    buildOverviewPage();
    buildReaderPage();

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(350);
    connect(m_searchTimer, &QTimer::timeout, this, &HadithView::applySearch);

    loadPreferences();
}

void HadithView::buildHeader(QVBoxLayout *root) {
    auto *header = new QWidget(this);
    header->setObjectName(QStringLiteral("hadithHeader"));
    auto *layout = new QVBoxLayout(header);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::mediumSpacing());
    m_title = new QLabel(header);
    m_title->setFont(Ui::headingFont(2));
    m_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    heading->addWidget(m_title);

    m_arabicTitle = new QLabel(header);
    m_arabicTitle->setFont(Ui::arabicFont(1.8));
    m_arabicTitle->setForegroundRole(QPalette::PlaceholderText);
    m_arabicTitle->setLayoutDirection(Qt::RightToLeft);
    heading->addWidget(m_arabicTitle);
    heading->addStretch(1);
    layout->addLayout(heading);

    m_metaLabel = Ui::mutedLabel({}, header);
    layout->addWidget(m_metaLabel);

    auto *controls = new QHBoxLayout;
    controls->setSpacing(Ui::Metrics::mediumSpacing());
    m_showArabic = new QCheckBox(tr("Арабский"), header);
    m_showArabic->setAccessibleName(tr("Показывать арабский текст"));
    m_showRussian = new QCheckBox(tr("Русский"), header);
    m_showRussian->setAccessibleName(tr("Показывать русский перевод"));
    controls->addWidget(m_showArabic);
    controls->addWidget(m_showRussian);
    controls->addStretch(1);
    m_readAll = new QPushButton(tr("Читать весь сборник"), header);
    m_readAll->setIcon(Ui::icon({QStringLiteral("document-open")}));
    controls->addWidget(m_readAll);
    layout->addLayout(controls);

    m_search = new QLineEdit(header);
    m_search->setObjectName(QStringLiteral("hadithSearch"));
    m_search->setPlaceholderText(tr("Поиск в сборнике — введите слово или фразу…"));
    m_search->setClearButtonEnabled(true);
    m_search->setAccessibleName(tr("Поиск по хадисам сборника"));
    m_search->addAction(Ui::icon({QStringLiteral("edit-find")},
                                 style()->standardIcon(QStyle::SP_FileDialogContentsView)),
                        QLineEdit::LeadingPosition);
    layout->addWidget(m_search);

    m_resultLabel = Ui::mutedLabel({}, header);
    m_resultLabel->setFont(Ui::scaledFont(m_resultLabel->font(), 0.9));
    m_resultLabel->setVisible(false);
    layout->addWidget(m_resultLabel);

    root->addWidget(header);

    connect(m_search, &QLineEdit::textChanged, this, [this] {
        m_searchTimer->start();
        if (m_search->text().trimmed().isEmpty() && m_searchActive) {
            applySearch();
        }
    });
    connect(m_readAll, &QPushButton::clicked, this, &HadithView::showAll);
    connect(m_showArabic, &QCheckBox::toggled, this, [this](bool checked) {
        m_data.setPref(QStringLiteral("hh_show_arabic"), checked);
        rebuildView(false);
    });
    connect(m_showRussian, &QCheckBox::toggled, this, [this](bool checked) {
        m_data.setPref(QStringLiteral("hh_show_russian"), checked);
        rebuildView(false);
    });
}

void HadithView::buildOverviewPage() {
    auto *page = new QWidget(m_contentStack);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *caption = new QLabel(tr("Главы сборника"), page);
    caption->setFont(Ui::scaledFont(caption->font(), 1.0, true));
    layout->addWidget(caption);

    m_chapterModel = new Reader::Model(this);
    m_chapterDelegate = new Reader::ChapterDelegate(this);
    m_chapterList = new Reader::CardListView(page);
    m_chapterList->setObjectName(QStringLiteral("hadithOverview"));
    m_chapterList->setAccessibleName(tr("Главы сборника"));
    m_chapterList->setViewMode(QListView::IconMode);
    m_chapterList->setMovement(QListView::Static);
    m_chapterList->setResizeMode(QListView::Adjust);
    m_chapterList->setFlow(QListView::LeftToRight);
    m_chapterList->setWrapping(true);
    m_chapterList->setGridSize(QSize(256, 112));
    m_chapterList->setSpacing(4);
    m_chapterList->setModel(m_chapterModel);
    m_chapterList->setItemDelegate(m_chapterDelegate);
    layout->addWidget(m_chapterList, 1);
    connect(m_chapterList, &QListView::clicked, this, [this](const QModelIndex &index) {
        openChapter(index.data(Reader::NumberRole).toInt());
    });

    m_contentStack->addWidget(page);
}

void HadithView::buildReaderPage() {
    auto *page = new QWidget(m_contentStack);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::smallSpacing());
    auto *back = new QToolButton(page);
    back->setText(tr("К главам"));
    back->setIcon(Ui::icon({QStringLiteral("go-previous")},
                           style()->standardIcon(QStyle::SP_ArrowLeft)));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setAutoRaise(true);
    connect(back, &QToolButton::clicked, this, &HadithView::backToOverview);
    heading->addWidget(back);
    m_readerSummary = Ui::mutedLabel({}, page);
    heading->addWidget(m_readerSummary);
    heading->addStretch(1);
    layout->addLayout(heading);

    m_readerModel = new Reader::Model(this);
    m_readerDelegate = new Reader::HadithCardDelegate(this);
    m_readerList = new Reader::CardListView(page);
    m_readerList->setObjectName(QStringLiteral("hadithReader"));
    m_readerList->setAccessibleName(tr("Хадисы"));
    m_readerList->setModel(m_readerModel);
    m_readerList->setItemDelegate(m_readerDelegate);
    m_readerList->setCardDelegate(m_readerDelegate);
    m_readerList->detailRequested = [this](const QModelIndex &index) {
        openDetailIndex(index);
    };
    layout->addWidget(m_readerList, 1);

    auto *loadRow = new QHBoxLayout;
    loadRow->addStretch(1);
    m_loadMore = new QPushButton(page);
    m_loadMore->setIcon(Ui::icon({QStringLiteral("view-more")},
                                 style()->standardIcon(QStyle::SP_ArrowDown)));
    loadRow->addWidget(m_loadMore);
    loadRow->addStretch(1);
    layout->addLayout(loadRow);
    connect(m_loadMore, &QPushButton::clicked, this, [this] {
        const QVector<QJsonObject> rows = visibleRows();
        const int start = m_readerModel->totalRowCount();
        const int end = qMin(m_visibleCount + PAGE, rows.size());
        m_visibleCount = end;
        QVector<Reader::Row> appended;
        for (int index = start; index < end; ++index) {
            appended.append(makeRow(rows.at(index)));
        }
        m_readerModel->appendRows(appended);
        const int remaining = rows.size() - end;
        m_loadMore->setVisible(remaining > 0);
        m_loadMore->setText(tr("Показать ещё (%1)").arg(qMin(PAGE, remaining)));
    });

    m_contentStack->addWidget(page);
}

void HadithView::loadPreferences() {
    const bool arabic = m_data.boolPref(QStringLiteral("hh_show_arabic"), true);
    const bool russian = m_data.boolPref(QStringLiteral("hh_show_russian"), true);
    const QSignalBlocker blockArabic(m_showArabic);
    const QSignalBlocker blockRussian(m_showRussian);
    m_showArabic->setChecked(arabic);
    m_showRussian->setChecked(russian);
}

void HadithView::showCollection(const QString &id) {
    if (id.isEmpty()) {
        return;
    }
    if (id == m_id && !m_rows.isEmpty()) {
        showOverview();
        m_chapterList->scrollToTop();
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_id = id;
    m_collection = {};
    m_rows.clear();
    m_rowsLoaded = false;
    m_hasRussian = false;
    m_sections = {};
    for (const QJsonValue &value :
         m_collection.value(QStringLiteral("rows")).toArray()) {
        m_rows.append(value.toObject());
    }

    m_meta = {};
    for (const QJsonValue &value :
         m_data.hadithMeta().value(QStringLiteral("collections")).toArray()) {
        if (value.toObject().value(QStringLiteral("id")).toString() == id) {
            m_meta = value.toObject();
            break;
        }
    }
    // Resolve chapter metadata from the (small) meta document.  The full
    // collection is parsed lazily when a reader/search actually needs it.
    const QJsonObject metaRoot = m_data.hadithMeta();
    const QJsonObject editions = metaRoot.value(QStringLiteral("editions")).toObject();
    const bool hasRussian = m_meta.value(QStringLiteral("has_russian")).toBool();
    const QString rusKey = QStringLiteral("rus-") + id;
    const QString araKey = QStringLiteral("ara-") + id;
    const QString editionKey =
        hasRussian && editions.contains(rusKey) ? rusKey : araKey;
    m_sections = editions.value(editionKey).toObject()
                     .value(QStringLiteral("sections")).toArray();
    m_hasRussian = hasRussian;
    QApplication::restoreOverrideCursor();

    m_basePage = BasePage::Overview;
    m_chapter = 0;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    updateHeader();
    rebuildView();
    emit collectionChanged(id);
}

void HadithView::ensureRows() {
    if (m_rowsLoaded || m_id.isEmpty()) {
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_collection = m_data.collection(m_id);
    m_rows.clear();
    for (const QJsonValue &value :
         m_collection.value(QStringLiteral("rows")).toArray()) {
        m_rows.append(value.toObject());
    }
    if (m_sections.isEmpty()) {
        m_sections = m_collection.value(QStringLiteral("sections")).toArray();
    }
    m_hasRussian = m_collection.value(QStringLiteral("hasRussian")).toBool();
    m_rowsLoaded = true;
    QApplication::restoreOverrideCursor();
}

void HadithView::showOverview() {
    if (m_id.isEmpty()) {
        return;
    }
    if (m_basePage == BasePage::Overview && !m_searchActive
        && m_search->text().trimmed().isEmpty()) {
        m_chapterList->scrollToTop();
        return;
    }
    m_basePage = BasePage::Overview;
    m_chapter = 0;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    rebuildView();
    m_chapterList->scrollToTop();
}

void HadithView::showChapter(int id) {
    if (m_rows.isEmpty()) {
        return;
    }
    openChapter(id);
}

QString HadithView::displayName() const {
    return valueOr(m_meta, "name_ru", valueOr(m_collection, "nameRu", m_id));
}

void HadithView::updateHeader() {
    m_title->setText(displayName());
    const QString arabic = valueOr(m_meta, "name_ar", valueOr(m_collection, "nameAr"));
    m_arabicTitle->setText(arabic);
    m_arabicTitle->setVisible(!arabic.isEmpty());

    const int count = m_meta.value(QStringLiteral("hadiths_count"))
                          .toInt(m_rows.size());
    const int sections = m_sections.size();
    m_metaLabel->setText(tr("%1 · %2 %3 · %4 %5")
                             .arg(valueOr(m_meta, "author_ru"))
                             .arg(Ui::Text::number(count))
                             .arg(Ui::Text::plural(count, tr("хадис"), tr("хадиса"),
                                                   tr("хадисов")))
                             .arg(sections)
                             .arg(Ui::Text::plural(sections, tr("глава"), tr("главы"),
                                                   tr("глав"))));

    m_readAll->setVisible(m_basePage == BasePage::Overview && !m_searchActive);

    if (m_searchActive) {
        const int found = searchRows().size();
        m_resultLabel->setVisible(true);
        QString text = tr("Найдено: %1").arg(Ui::Text::number(found));
        if (found == SEARCH_CAP) {
            text += tr(" (показаны первые 1000 совпадений)");
        }
        m_resultLabel->setText(text + QStringLiteral(" · ") + displayName());
    } else {
        m_resultLabel->setVisible(false);
    }
}

QVector<QJsonObject> HadithView::chapterRows(int id) const {
    QVector<QJsonObject> rows;
    for (const QJsonObject &row : m_rows) {
        const QJsonValue book = row.value(QStringLiteral("book"));
        if (book.isDouble() && book.toInt() == id) {
            rows.append(row);
        }
    }
    if (!rows.isEmpty()) {
        return rows;
    }
    for (const QJsonValue &value : m_sections) {
        const QJsonObject sectionObject = value.toObject();
        if (sectionObject.value(QStringLiteral("id")).toInt() != id) {
            continue;
        }
        const int first = sectionObject.value(QStringLiteral("first")).toInt();
        const int last = sectionObject.value(QStringLiteral("last")).toInt();
        if (first > 0 && last >= first) {
            for (const QJsonObject &row : m_rows) {
                const int number = row.value(QStringLiteral("n")).toInt();
                if (number >= first && number <= last) {
                    rows.append(row);
                }
            }
        }
        break;
    }
    return rows;
}

QVector<QJsonObject> HadithView::searchRows() const {
    const QString query = m_search->text().trimmed();
    if (query.size() < 2) {
        return {};
    }
    const bool showArabic = m_showArabic->isChecked();
    const bool showRussian = m_showRussian->isChecked();
    const QString lower = query.toCaseFolded();
    QVector<QJsonObject> rows;
    for (const QJsonObject &row : m_rows) {
        QStringList fields;
        if (showArabic) {
            fields << valueOr(row, "ar");
        }
        if (showRussian) {
            fields << Ui::Text::stripHtml(valueOr(row, "ru"));
        }
        if (fields.join(QLatin1Char(' ')).toCaseFolded().contains(lower)) {
            rows.append(row);
            if (rows.size() >= SEARCH_CAP) {
                break;
            }
        }
    }
    return rows;
}

QVector<QJsonObject> HadithView::visibleRows() const {
    if (m_searchActive) {
        return searchRows();
    }
    if (m_basePage == BasePage::Chapter) {
        return chapterRows(m_chapter);
    }
    if (m_basePage == BasePage::All) {
        return m_rows;
    }
    return {};
}

int HadithView::totalRowsForView() const {
    return visibleRows().size();
}

Reader::Row HadithView::makeRow(const QJsonObject &row) const {
    Reader::Row result;
    result.kind = Reader::HadithKind;
    result.number = row.value(QStringLiteral("n")).toInt();
    result.reference = referenceLabel(row);
    result.referenceLabel = tr("№ %1").arg(result.number);
    result.arabic = valueOr(row, "ar");
    result.translation = Ui::Text::stripHtml(valueOr(row, "ru"));
    result.missingRussian =
        result.translation.isEmpty() && m_showRussian->isChecked()
        && m_hasRussian;
    return result;
}

Reader::Row HadithView::makeChapterRow(const QJsonObject &section) const {
    Reader::Row row;
    row.kind = Reader::HadithKind;
    row.number = section.value(QStringLiteral("id")).toInt();
    const QString name = valueOr(section, "name_ru",
                                 valueOr(section, "name_en",
                                         tr("Глава %1").arg(row.number)));
    row.reference = name;
    row.arabic = valueOr(section, "name_ar");
    const int first = section.value(QStringLiteral("first")).toInt();
    const int last = section.value(QStringLiteral("last")).toInt();
    const int count = first > 0 && last >= first ? last - first + 1 : 0;
    row.referenceLabel = count > 0
                             ? tr("%1 по диапазону нумерации").arg(
                                   Ui::Text::number(count))
                             : tr("Открыть главу");
    return row;
}

void HadithView::rebuildView(bool resetVisible) {
    updateHeader();
    if (m_basePage == BasePage::Overview && !m_searchActive) {
        rebuildOverview();
        m_contentStack->setCurrentIndex(0);
    } else {
        rebuildReader(resetVisible);
        m_contentStack->setCurrentIndex(1);
    }
}

void HadithView::rebuildOverview() {
    QVector<Reader::Row> rows;
    rows.reserve(m_sections.size());
    for (const QJsonValue &value : m_sections) {
        rows.append(makeChapterRow(value.toObject()));
    }
    m_chapterModel->setRows(rows);
}

void HadithView::rebuildReader(bool resetVisible) {
    const int previousScroll = m_readerList->verticalScrollBar()->value();
    const QVector<QJsonObject> rows = visibleRows();
    if (resetVisible || m_visibleCount < PAGE) {
        m_visibleCount = PAGE;
    }
    const int shown = qMin(m_visibleCount, rows.size());

    ReaderOptions options;
    options.showArabic = m_showArabic->isChecked();
    options.showTranslation = m_showRussian->isChecked();
    m_readerDelegate->setOptions(options);

    QVector<Reader::Row> modelRows;
    modelRows.reserve(shown);
    for (int index = 0; index < shown; ++index) {
        modelRows.append(makeRow(rows.at(index)));
    }
    m_readerModel->setRows(modelRows);

    const int remaining = rows.size() - shown;
    m_loadMore->setVisible(remaining > 0);
    m_loadMore->setText(tr("Показать ещё (%1)").arg(qMin(PAGE, remaining)));

    QString summary;
    if (m_searchActive) {
        summary = tr("Результаты поиска в сборнике");
    } else if (m_basePage == BasePage::All) {
        summary = tr("Весь сборник");
    } else {
        summary = tr("Глава %1").arg(m_chapter);
    }
    summary += tr(" · %1 %2")
                   .arg(Ui::Text::number(rows.size()))
                   .arg(Ui::Text::plural(rows.size(), tr("хадис"), tr("хадиса"),
                                         tr("хадисов")));
    m_readerSummary->setText(summary);

    if (resetVisible) {
        m_readerList->scrollToTop();
    } else {
        m_readerList->verticalScrollBar()->setValue(previousScroll);
    }
}

void HadithView::openChapter(int id) {
    ensureRows();
    m_chapter = id;
    m_basePage = BasePage::Chapter;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    rebuildView();
    m_readerList->scrollToTop();
}

void HadithView::showAll() {
    ensureRows();
    m_basePage = BasePage::All;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    rebuildView();
    m_readerList->scrollToTop();
}

void HadithView::backToOverview() {
    m_basePage = BasePage::Overview;
    m_chapter = 0;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    rebuildView();
    m_chapterList->scrollToTop();
}

void HadithView::applySearch() {
    const QString query = m_search->text().trimmed();
    const bool active = query.size() >= 2;
    if (active) {
        ensureRows();
    }
    if (m_searchActive == active) {
        if (active) {
            rebuildView();
        }
        return;
    }
    m_searchActive = active;
    rebuildView();
}

void HadithView::openDetailIndex(const QModelIndex &index) {
    if (!index.isValid()) {
        return;
    }
    const int number = index.data(Reader::NumberRole).toInt();
    for (const QJsonObject &row : m_rows) {
        if (row.value(QStringLiteral("n")).toInt() == number) {
            auto *overlay = new HadithDetailOverlay(row, displayName(), window());
            overlay->openOverlay();
            return;
        }
    }
}

void HadithView::focusSearch() {
    m_search->setFocus();
    m_search->selectAll();
}
