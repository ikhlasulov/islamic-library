#include "hadith/HadithView.h"

#include "DataStore.h"
#include "reader/ReaderDetailPage.h"
#include "reader/ReaderModel.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QFontInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QString referenceLabel(const QJsonObject &row) {
    const int number = row.value(QStringLiteral("n")).toInt();
    const auto book = row.value(QStringLiteral("book"));
    const auto reference = row.value(QStringLiteral("ref"));
    if (!book.isDouble() && !book.isString()) {
        return QObject::tr("№ %1").arg(number);
    }
    const QString bookLabel = book.toInt() == 0 ? QObject::tr("Введение")
                                                : QObject::tr("Книга %1").arg(book.toInt());
    const QString refLabel =
        reference.isNull() || reference.isUndefined()
            ? QString::number(number)
            : (reference.isDouble() ? QString::number(reference.toInt())
                                    : reference.toString());
    return QStringLiteral("%1 · № %2").arg(bookLabel, refLabel);
}

QString section(const QString &title, const QString &text, bool arabic) {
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
                   .arg(family, QString::number(base * 1.55, 'f', 1),
                        text.toHtmlEscaped().replace(QLatin1Char('\n'),
                                                     QStringLiteral("<br>")));
    } else {
        body = QStringLiteral("<p>%1</p>").arg(Ui::Text::escapedMultiline(text));
    }
    return QStringLiteral("<h3>%1</h3>%2").arg(title.toHtmlEscaped(), body);
}

} // namespace

HadithView::HadithView(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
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

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(350);
    connect(m_searchTimer, &QTimer::timeout, this, &HadithView::applySearch);

    connect(m_overview, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item) {
            openChapter(item->data(Qt::UserRole).toInt());
        }
    });
    connect(m_overview, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (item) {
            openChapter(item->data(Qt::UserRole).toInt());
        }
    });
    connect(m_list, &QListView::clicked, this, &HadithView::openDetail);
    connect(m_list, &QListView::activated, this, &HadithView::openDetail);
    connect(m_back, &QToolButton::clicked, this, &HadithView::backToOverview);
    connect(m_readAll, &QPushButton::clicked, this, &HadithView::showAll);

    loadPreferences();
}

void HadithView::buildHeader(QVBoxLayout *layout) {
    auto *heading = new QHBoxLayout;
    heading->setSpacing(Ui::Metrics::mediumSpacing());
    m_back = new QToolButton(this);
    m_back->setText(tr("К главам"));
    m_back->setIcon(Ui::icon({QStringLiteral("go-previous")}));
    m_back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_back->setAutoRaise(true);
    m_back->setVisible(false);
    heading->addWidget(m_back);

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
    layout->addLayout(heading);

    m_metaLabel = Ui::mutedLabel({}, this);
    layout->addWidget(m_metaLabel);

    auto *switches = new QHBoxLayout;
    switches->setSpacing(Ui::Metrics::largeSpacing());
    m_showArabic = new QCheckBox(tr("Арабский текст"), this);
    m_showArabic->setChecked(true);
    m_showRussian = new QCheckBox(tr("Русский перевод"), this);
    m_showRussian->setChecked(true);
    switches->addWidget(m_showArabic);
    switches->addWidget(m_showRussian);
    switches->addStretch(1);
    m_readAll = new QPushButton(tr("Читать весь сборник"), this);
    m_readAll->setIcon(Ui::icon({QStringLiteral("document-open")}));
    switches->addWidget(m_readAll);
    layout->addLayout(switches);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Поиск в сборнике"));
    m_search->setClearButtonEnabled(true);
    m_search->setAccessibleName(tr("Поиск по хадисам сборника"));
    layout->addWidget(m_search);

    m_resultLabel = Ui::mutedLabel({}, this);
    m_resultLabel->setFont(Ui::scaledFont(m_resultLabel->font(), 0.88));
    m_resultLabel->setVisible(false);
    layout->addWidget(m_resultLabel);

    connect(m_search, &QLineEdit::textChanged, this, [this] {
        m_searchTimer->start();
    });
    auto languageChanged = [this] {
        if (m_searchActive && m_search->text().trimmed().size() >= 2) {
            applySearch();
        } else {
            rebuildModel();
        }
    };
    connect(m_showArabic, &QCheckBox::toggled, this, [this, languageChanged](bool checked) {
        m_data.setPref(QStringLiteral("hh_show_arabic"), checked);
        languageChanged();
    });
    connect(m_showRussian, &QCheckBox::toggled, this, [this, languageChanged](bool checked) {
        m_data.setPref(QStringLiteral("hh_show_russian"), checked);
        languageChanged();
    });
}

void HadithView::buildPages(QVBoxLayout *layout) {
    m_pages = new QStackedWidget(this);
    layout->addWidget(m_pages, 1);

    m_overview = new QListWidget(m_pages);
    m_overview->setObjectName(QStringLiteral("hadithOverview"));
    m_overview->setUniformItemSizes(true);
    m_overview->setAlternatingRowColors(false);
    m_overview->setFrameShape(QFrame::NoFrame);
    m_overview->setAccessibleName(tr("Главы сборника"));
    m_pages->addWidget(m_overview);

    m_readerPage = new QWidget(m_pages);
    auto *readerLayout = new QVBoxLayout(m_readerPage);
    readerLayout->setContentsMargins(0, 0, 0, 0);
    readerLayout->setSpacing(0);
    m_readerStack = new QStackedWidget(m_readerPage);
    readerLayout->addWidget(m_readerStack, 1);

    m_list = new QListView(m_readerStack);
    m_list->setObjectName(QStringLiteral("hadithReader"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setUniformItemSizes(false);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setAccessibleName(tr("Хадисы"));
    m_readerStack->addWidget(m_list);

    m_empty = new Ui::EmptyState(m_readerStack);
    m_empty->setObjectName(QStringLiteral("hadithEmpty"));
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
                connect(copy, &QAction::triggered, this, [this, index] { copyCurrentRow(); });
                menu->popup(m_list->viewport()->mapToGlobal(position));
                menu->setAttribute(Qt::WA_DeleteOnClose);
            });

    m_pages->addWidget(m_readerPage);

    m_detail = new ReaderDetailPage(m_pages);
    m_detail->setObjectName(QStringLiteral("hadithDetail"));
    m_detail->setBackText(tr("К хадисам"));
    connect(m_detail, &ReaderDetailPage::backRequested, this, [this] {
        m_header->setVisible(true);
        m_pages->setCurrentIndex(1);
        updateHeader();
    });
    connect(m_detail, &ReaderDetailPage::copyRequested, this,
            &HadithView::copyCurrentRow);
    m_pages->addWidget(m_detail);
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
        m_basePage = BasePage::Overview;
        m_chapter = 0;
        m_searchActive = false;
        m_searchTimer->stop();
        {
            const QSignalBlocker blocker(m_search);
            m_search->clear();
        }
        updateHeader();
        rebuildOverview();
        m_header->setVisible(true);
        m_pages->setCurrentIndex(0);
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_id = id;
    m_collection = m_data.collection(id);
    m_rows.clear();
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
    QApplication::restoreOverrideCursor();

    m_basePage = BasePage::Overview;
    m_baseRows = m_rows;
    m_chapter = 0;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    updateHeader();
    rebuildOverview();
    m_header->setVisible(true);
    m_pages->setCurrentIndex(0);
    emit collectionChanged(id);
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
    const int sections = m_collection.value(QStringLiteral("sections")).toArray().size();
    m_metaLabel->setText(tr("%1 · %2 %3 · %4 %5")
                             .arg(valueOr(m_meta, "author_ru"))
                             .arg(Ui::Text::number(count))
                             .arg(Ui::Text::plural(count, tr("хадис"), tr("хадиса"),
                                                   tr("хадисов")))
                             .arg(sections)
                             .arg(Ui::Text::plural(sections, tr("глава"), tr("главы"),
                                                   tr("глав"))));
    const int page = m_pages->currentIndex();
    m_back->setVisible(page == 1);
    m_readAll->setVisible(page == 0);

    if (m_searchActive && m_search->text().trimmed().size() >= 2) {
        m_resultLabel->setVisible(true);
        m_resultLabel->setText(
            tr("Найдено: %1 · %2")
                .arg(Ui::Text::number(m_model->totalRowCount()))
                .arg(displayName()));
    } else {
        m_resultLabel->setVisible(false);
    }
}

void HadithView::rebuildOverview() {
    m_overview->clear();
    const QJsonArray sections =
        m_collection.value(QStringLiteral("sections")).toArray();
    for (const QJsonValue &value : sections) {
        const QJsonObject sectionObject = value.toObject();
        const int id = sectionObject.value(QStringLiteral("id")).toInt();
        const QString name = valueOr(sectionObject, "name_ru",
                                     valueOr(sectionObject, "name_en",
                                             tr("Глава %1").arg(id)));
        const int first = sectionObject.value(QStringLiteral("first")).toInt();
        const int last = sectionObject.value(QStringLiteral("last")).toInt();
        const int count = first > 0 && last >= first ? last - first + 1 : 0;

        auto *item = new QListWidgetItem(
            QStringLiteral("%1. %2 · %3")
                .arg(id)
                .arg(name)
                .arg(count > 0 ? tr("%1 хадисов").arg(count) : tr("Открыть главу")),
            m_overview);
        item->setData(Qt::UserRole, id);
        const QString arabic = valueOr(sectionObject, "name_ar");
        if (!arabic.isEmpty()) {
            item->setToolTip(arabic);
        }
    }
}

QList<QJsonObject> HadithView::chapterRows(int id) const {
    QList<QJsonObject> rows;
    for (const QJsonObject &row : m_rows) {
        const auto book = row.value(QStringLiteral("book"));
        if (book.isDouble() && book.toInt() == id) {
            rows.append(row);
        }
    }
    if (!rows.isEmpty()) {
        return rows;
    }
    const QJsonArray sections =
        m_collection.value(QStringLiteral("sections")).toArray();
    for (const QJsonValue &value : sections) {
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

void HadithView::openChapter(int id) {
    m_chapter = id;
    m_basePage = BasePage::Chapter;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    const QList<QJsonObject> rows = chapterRows(id);
    m_baseRows.clear();
    for (const QJsonObject &row : rows) {
        m_baseRows.append(row);
    }
    updateHeader();
    rebuildModel();
    m_header->setVisible(true);
    m_pages->setCurrentIndex(1);
    updateHeader();
}

void HadithView::showAll() {
    m_basePage = BasePage::All;
    m_searchActive = false;
    m_searchTimer->stop();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    m_baseRows = m_rows;
    updateHeader();
    rebuildModel();
    m_header->setVisible(true);
    m_pages->setCurrentIndex(1);
    updateHeader();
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
    updateHeader();
    rebuildOverview();
    m_header->setVisible(true);
    m_pages->setCurrentIndex(0);
    updateHeader();
}

void HadithView::rebuildModel() {
    if (!m_searchActive && m_basePage == BasePage::Overview) {
        updateHeader();
        return;
    }
    const bool showArabic = m_showArabic->isChecked();
    const bool showRussian = m_showRussian->isChecked();
    m_delegate->setOptions({showArabic, false, showRussian, false, false});

    const QVector<QJsonObject> rows = m_searchActive ? m_rows : m_baseRows;
    const QString query = m_searchActive ? m_search->text().trimmed() : QString();
    QVector<Reader::Row> modelRows;
    modelRows.reserve(rows.size());
    for (const QJsonObject &row : rows) {
        Reader::Row modelRow;
        modelRow.number = row.value(QStringLiteral("n")).toInt();
        modelRow.reference = referenceLabel(row);
        if (showArabic) {
            modelRow.arabic = row.value(QStringLiteral("ar")).toString();
        }
        if (showRussian) {
            modelRow.translation = Ui::Text::stripHtml(
                row.value(QStringLiteral("ru")).toString());
        }
        QStringList fields;
        if (showArabic) {
            fields << modelRow.arabic;
        }
        if (showRussian) {
            fields << modelRow.translation;
        }
        modelRow.searchText = fields.join(QLatin1Char(' '));
        if (!query.isEmpty()
            && !modelRow.searchText.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        modelRows.append(modelRow);
    }
    const bool lazy = m_searchActive || m_basePage == BasePage::All;
    m_delegate->clearCache();
    m_model->setRows(modelRows, lazy ? 40 : 0);
    m_proxy->setQuery({});
    const bool empty = m_model->totalRowCount() == 0;
    if (m_searchActive) {
        if (empty) {
            m_empty->setMessage(tr("Ничего не найдено"),
                                tr("Измените запрос или очистите поиск."));
            m_empty->setAction(tr("Очистить поиск"),
                               Ui::icon({QStringLiteral("edit-clear")}));
        }
        m_readerStack->setCurrentWidget(empty ? static_cast<QWidget *>(m_empty)
                                              : static_cast<QWidget *>(m_list));
    }
    updateHeader();
}

void HadithView::applySearch() {
    const QString query = m_search->text().trimmed();
    if (query.size() < 2) {
        if (m_searchActive) {
            m_searchActive = false;
            rebuildModel();
            if (m_basePage == BasePage::Overview) {
                rebuildOverview();
                m_pages->setCurrentIndex(0);
            } else {
                m_pages->setCurrentIndex(1);
            }
            updateHeader();
        }
        m_readerStack->setCurrentWidget(m_list);
        return;
    }

    m_searchActive = true;
    rebuildModel();
    m_pages->setCurrentIndex(1);
    updateHeader();
}

void HadithView::openDetail(const QModelIndex &proxyIndex) {
    if (!proxyIndex.isValid()) {
        return;
    }
    const QModelIndex source = m_proxy->mapToSource(proxyIndex);
    const int number = source.data(Reader::NumberRole).toInt();
    for (const QJsonObject &row : m_rows) {
        if (row.value(QStringLiteral("n")).toInt() == number) {
            m_detailRow = row;
            m_detail->setContent(tr("Хадис № %1").arg(number), displayName(),
                                 detailHtml(row, displayName()));
            m_header->setVisible(false);
            m_pages->setCurrentIndex(2);
            updateHeader();
            m_detail->focusBack();
            return;
        }
    }
}

void HadithView::copyCurrentRow() {
    if (m_pages->currentIndex() == 2 && !m_detailRow.isEmpty()) {
        copyRow(m_detailRow);
        return;
    }
    const QModelIndex index = m_list->currentIndex();
    if (index.isValid()) {
        const QModelIndex source = m_proxy->mapToSource(index);
        const int number = source.data(Reader::NumberRole).toInt();
        for (const QJsonObject &row : m_rows) {
            if (row.value(QStringLiteral("n")).toInt() == number) {
                copyRow(row);
                return;
            }
        }
    }
}

void HadithView::copyRow(const QJsonObject &row) {
    if (row.isEmpty()) {
        return;
    }
    QApplication::clipboard()->setText(copyText(row));
    emit statusMessage(tr("Текст скопирован"));
}

QString HadithView::detailHtml(const QJsonObject &row,
                               const QString &collectionName) const {
    const int number = row.value(QStringLiteral("n")).toInt();
    QString html = QStringLiteral("<html><body>");
    html += section(tr("Арабский текст"), valueOr(row, "ar"), true);
    html += section(tr("Русский перевод"),
                    Ui::Text::stripHtml(valueOr(row, "ru")), false);
    if (valueOr(row, "ar").trimmed().isEmpty() && valueOr(row, "ru").trimmed().isEmpty()) {
        html += QStringLiteral("<p><i>%1</i></p>")
                    .arg(tr("Эта запись присутствует в нумерации сборника, но основной "
                            "текст не передан в источнике данных."));
    }

    html += QStringLiteral("<h3>Сведения</h3><table cellpadding=\"4\">");
    html += QStringLiteral("<tr><td>Сборник</td><td>%1</td></tr>")
                .arg(collectionName.toHtmlEscaped());
    html += QStringLiteral("<tr><td>Номер хадиса</td><td>%1</td></tr>").arg(number);
    const auto book = row.value(QStringLiteral("book"));
    if (!book.isNull() && !book.isUndefined()) {
        html += QStringLiteral("<tr><td>Книга / глава</td><td>%1</td></tr>")
                    .arg(book.toInt() == 0 ? tr("Введение (книга 0)")
                                           : QString::number(book.toInt()));
    }
    const auto reference = row.value(QStringLiteral("ref"));
    if (!reference.isNull() && !reference.isUndefined()) {
        html += QStringLiteral("<tr><td>Номер в ссылке источника</td><td>%1</td></tr>")
                    .arg(reference.isDouble() ? QString::number(reference.toInt())
                                              : reference.toString().toHtmlEscaped());
    }
    html += QStringLiteral("</table></body></html>");
    return html;
}

QString HadithView::copyText(const QJsonObject &row) const {
    QStringList parts;
    if (!valueOr(row, "ar").isEmpty()) {
        parts << valueOr(row, "ar");
    }
    if (!valueOr(row, "ru").isEmpty()) {
        parts << Ui::Text::stripHtml(valueOr(row, "ru"));
    }
    return parts.join(QStringLiteral("\n\n"));
}

void HadithView::focusSearch() {
    if (m_pages->currentIndex() == 2) {
        m_header->setVisible(true);
        m_pages->setCurrentIndex(1);
        updateHeader();
    }
    m_search->setFocus();
    m_search->selectAll();
}
