#include "Sidebar.h"

#include "Common.h"
#include "DataStore.h"

#include <QApplication>
#include <QBrush>
#include <QComboBox>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace {

enum SidebarRole {
    IdRole = Qt::UserRole + 1,
    NameRole,
    SubtitleRole,
    CountRole,
    SearchRole,
    ArabicRole,
};

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

class SuraDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override {
        Q_UNUSED(option);
        Q_UNUSED(index);
        const int line = qMax(QFontMetrics(QApplication::font()).height(),
                              QFontMetrics(Ui::arabicFont(1.1)).height());
        return {220, line + 2 * Ui::Metrics::smallSpacing() + 8};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        opt.text.clear();
        QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

        const bool selected = option.state & QStyle::State_Selected;
        const bool arabic = index.data(ArabicRole).toBool();
        const QColor textColor = selected
                                     ? option.palette.color(QPalette::HighlightedText)
                                     : option.palette.color(QPalette::Text);
        const QColor mutedColor = selected
                                      ? option.palette.color(QPalette::HighlightedText)
                                      : option.palette.color(QPalette::PlaceholderText);

        const int pad = Ui::Metrics::smallSpacing();
        const QRect content = option.rect.adjusted(pad, 2, -pad, -2);

        const QFont numberFont = Ui::monoFont(0.82);
        const QFontMetrics numberMetrics(numberFont);
        const int numberWidth = numberMetrics.horizontalAdvance(QStringLiteral("000")) + 8;

        const QFont countFont = Ui::monoFont(0.78);
        const QFontMetrics countMetrics(countFont);
        const QString countText = index.data(CountRole).toString();
        const int countWidth = countMetrics.horizontalAdvance(countText) + 12;

        const QRect numberRect(content.left(), content.top(), numberWidth,
                               content.height());
        painter->save();
        painter->setFont(numberFont);
        painter->setPen(mutedColor);
        painter->drawText(numberRect, Qt::AlignRight | Qt::AlignVCenter,
                          QStringLiteral("%1").arg(index.data(IdRole).toInt(), 3, 10,
                                                   QLatin1Char('0')));

        const int gap = Ui::Metrics::smallSpacing();
        const QRect nameRect(content.left() + numberWidth + gap, content.top(),
                             qMax(0, content.width() - numberWidth - countWidth
                                          - 2 * gap),
                             content.height());
        QFont nameFont = arabic ? Ui::arabicFont(1.12) : QApplication::font();
        const QFontMetrics nameMetrics(nameFont);
        const QString name = nameMetrics.elidedText(
            index.data(NameRole).toString(), Qt::ElideRight, nameRect.width());
        painter->setFont(nameFont);
        painter->setPen(textColor);
        painter->drawText(nameRect,
                          (arabic ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                          name);

        const QRect badgeRect(content.right() - countWidth, content.center().y() - 9,
                              countWidth, 18);
        QColor badgeColor = selected ? option.palette.color(QPalette::Highlight)
                                     : option.palette.color(QPalette::Button);
        if (selected) {
            badgeColor = badgeColor.lighter(125);
        }
        painter->setPen(Qt::NoPen);
        painter->setBrush(badgeColor);
        painter->drawRoundedRect(badgeRect, 4, 4);
        painter->setFont(countFont);
        painter->setPen(mutedColor);
        painter->drawText(badgeRect, Qt::AlignCenter, countText);
        painter->restore();
    }
};

class BookDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override {
        Q_UNUSED(option);
        Q_UNUSED(index);
        const int line = QFontMetrics(QApplication::font()).height();
        return {220, 2 * line + 2 * Ui::Metrics::smallSpacing() + 10};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        opt.text.clear();
        QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

        const bool selected = option.state & QStyle::State_Selected;
        const QColor textColor = selected
                                     ? option.palette.color(QPalette::HighlightedText)
                                     : option.palette.color(QPalette::Text);
        const QColor mutedColor = selected
                                      ? option.palette.color(QPalette::HighlightedText)
                                      : option.palette.color(QPalette::PlaceholderText);

        const int pad = Ui::Metrics::smallSpacing();
        const QRect content = option.rect.adjusted(pad, 4, -pad, -4);
        const int line = QFontMetrics(QApplication::font()).height();
        const QFont countFont = Ui::monoFont(0.78);
        const QFontMetrics countMetrics(countFont);
        const QString countText = index.data(CountRole).toString();
        const int countWidth = countMetrics.horizontalAdvance(countText) + 12;

        QFont nameFont = QApplication::font();
        nameFont.setWeight(QFont::DemiBold);
        const QFontMetrics nameMetrics(nameFont);
        const QRect nameRect(content.left(), content.top(),
                             qMax(0, content.width() - countWidth - 8), line);
        painter->save();
        painter->setFont(nameFont);
        painter->setPen(textColor);
        painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                          nameMetrics.elidedText(index.data(NameRole).toString(),
                                                 Qt::ElideRight, nameRect.width()));

        const QRect badgeRect(content.right() - countWidth, content.top() + (line - 18) / 2,
                              countWidth, 18);
        QColor badgeColor = selected ? option.palette.color(QPalette::Highlight)
                                     : option.palette.color(QPalette::Button);
        if (selected) {
            badgeColor = badgeColor.lighter(125);
        }
        painter->setPen(Qt::NoPen);
        painter->setBrush(badgeColor);
        painter->drawRoundedRect(badgeRect, 4, 4);
        painter->setFont(countFont);
        painter->setPen(mutedColor);
        painter->drawText(badgeRect, Qt::AlignCenter, countText);

        painter->setFont(Ui::scaledFont(QApplication::font(), 0.9));
        painter->setPen(mutedColor);
        const QRect subtitleRect(content.left(), content.top() + line + 2,
                                 content.width(), line);
        painter->drawText(
            subtitleRect, Qt::AlignLeft | Qt::AlignVCenter,
            QFontMetrics(painter->font())
                .elidedText(index.data(SubtitleRole).toString(), Qt::ElideRight,
                            subtitleRect.width()));
        painter->restore();
    }
};

void useSidebarBackground(QListWidget *list) {
    list->setBackgroundRole(QPalette::Window);
    list->viewport()->setBackgroundRole(QPalette::Window);
    list->viewport()->setAutoFillBackground(true);
}

QLineEdit *railSearch(QWidget *parent, const QString &placeholder,
                      const QString &accessibleName) {
    auto *edit = new QLineEdit(parent);
    edit->setPlaceholderText(placeholder);
    edit->setAccessibleName(accessibleName);
    edit->setClearButtonEnabled(true);
    edit->addAction(Ui::icon({QStringLiteral("edit-find")},
                             QApplication::style()->standardIcon(QStyle::SP_FileDialogContentsView)),
                    QLineEdit::LeadingPosition);
    return edit;
}

} // namespace

Sidebar::Sidebar(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
    setMinimumWidth(Ui::Metrics::gridUnit() * 12);
    setMaximumWidth(Ui::Metrics::gridUnit() * 18);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    buildBrand(layout);
    buildNavigation(layout);
    buildContext(layout);
}

void Sidebar::buildBrand(QVBoxLayout *layout) {
    auto *brand = new QWidget(this);
    auto *brandLayout = new QVBoxLayout(brand);
    brandLayout->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::mediumSpacing(),
                                    Ui::Metrics::pageMargin(), Ui::Metrics::mediumSpacing());
    brandLayout->setSpacing(0);

    auto *title = new QLabel(tr("Исламская библиотека"), brand);
    QFont titleFont = Ui::scaledFont(title->font(), 1.05, true);
    title->setFont(titleFont);
    title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    brandLayout->addWidget(title);

    auto *subtitle = Ui::mutedLabel(tr("Коран · Хадисы · Намаз"), brand);
    subtitle->setFont(Ui::scaledFont(subtitle->font(), 0.9));
    brandLayout->addWidget(subtitle);
    layout->addWidget(brand);

    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
}

void Sidebar::addSectionItem(const QString &title) {
    auto *item = new QListWidgetItem(title.toUpper(), m_nav);
    item->setFlags(Qt::NoItemFlags);
    item->setFont(Ui::scaledFont(m_nav->font(), 0.78, true));
    item->setForeground(QBrush(QApplication::palette().color(QPalette::PlaceholderText)));
    item->setData(IdRole, QString());
    item->setSizeHint(QSize(0, QFontMetrics(item->font()).height()
                                  + 2 * Ui::Metrics::smallSpacing() + 4));
    item->setTextAlignment(Qt::AlignLeft | Qt::AlignBottom);
}

void Sidebar::addNavigationItem(const QString &title, Section section,
                                const QIcon &sectionIcon) {
    auto *item = new QListWidgetItem(sectionIcon, title, m_nav);
    item->setData(IdRole, QString::number(static_cast<int>(section)));
    item->setSizeHint(QSize(0, QFontMetrics(m_nav->font()).height()
                                  + 2 * Ui::Metrics::smallSpacing() + 6));
}

void Sidebar::buildNavigation(QVBoxLayout *layout) {
    m_nav = new QListWidget(this);
    m_nav->setFrameShape(QFrame::NoFrame);
    m_nav->setSelectionMode(QAbstractItemView::SingleSelection);
    m_nav->setUniformItemSizes(true);
    m_nav->setIconSize(QSize(16, 16));
    m_nav->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setAccessibleName(tr("Разделы библиотеки"));
    m_nav->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_nav->setContentsMargins(0, Ui::Metrics::smallSpacing(), 0, Ui::Metrics::smallSpacing());
    useSidebarBackground(m_nav);

    addSectionItem(tr("Библиотека"));
    addNavigationItem(tr("Коран"), Section::Quran,
                      Ui::icon({QStringLiteral("bookmarks")}));
    addNavigationItem(tr("Хадисы"), Section::Hadith,
                      Ui::icon({QStringLiteral("document-multiple")}));

    addSectionItem(tr("Намаз"));
    addNavigationItem(tr("Молитвы"), Section::NamazPrayers,
                      Ui::icon({QStringLiteral("chronometer")}));
    addNavigationItem(tr("Омовение"), Section::NamazTaharat,
                      Ui::icon({QStringLiteral("raindrop")}));
    addNavigationItem(tr("Позы намаза"), Section::NamazPositions,
                      Ui::icon({QStringLiteral("user-identity")}));
    addNavigationItem(tr("О намазе"), Section::NamazAbout,
                      Ui::icon({QStringLiteral("help-about")}));

    int height = 2 * Ui::Metrics::smallSpacing();
    for (int row = 0; row < m_nav->count(); ++row) {
        height += m_nav->sizeHintForRow(row);
    }
    m_nav->setFixedHeight(height + 2 * m_nav->frameWidth());

    connect(m_nav, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                if (m_updating || !current) {
                    return;
                }
                const QString id = current->data(IdRole).toString();
                if (id.isEmpty()) {
                    return;
                }
                emit sectionActivated(static_cast<Section>(id.toInt()));
            });
    layout->addWidget(m_nav);

    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
}

void Sidebar::buildContext(QVBoxLayout *layout) {
    m_context = new QStackedWidget(this);
    layout->addWidget(m_context, 1);

    m_quranPage = new QWidget(m_context);
    buildQuranPage();
    m_context->addWidget(m_quranPage);

    m_hadithPage = new QWidget(m_context);
    buildHadithPage();
    m_context->addWidget(m_hadithPage);

    m_emptyPage = new QWidget(m_context);
    m_context->addWidget(m_emptyPage);
}

void Sidebar::buildQuranPage() {
    auto *layout = new QVBoxLayout(m_quranPage);
    layout->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::smallSpacing(),
                               Ui::Metrics::pageMargin(), Ui::Metrics::smallSpacing());
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *caption = Ui::captionLabel(tr("Суры"), m_quranPage);
    layout->addWidget(caption);

    m_suraSearch = railSearch(m_quranPage, tr("Название или номер…"),
                              tr("Поиск суры"));
    layout->addWidget(m_suraSearch);

    m_nameMode = new QComboBox(m_quranPage);
    m_nameMode->addItem(tr("По-русски"));
    m_nameMode->addItem(tr("Транслитерация"));
    m_nameMode->addItem(tr("По-арабски"));
    m_nameMode->setAccessibleName(tr("Отображать название"));
    const QString storedMode = m_data.pref(QStringLiteral("qo_suralisttype"),
                                           QStringLiteral("russian"));
    m_nameMode->setCurrentIndex(storedMode == QLatin1String("arabic")      ? 2
                                : storedMode == QLatin1String("translit") ? 1
                                                                          : 0);
    layout->addWidget(m_nameMode);

    m_suraList = new QListWidget(m_quranPage);
    m_suraList->setObjectName(QStringLiteral("suraRail"));
    m_suraList->setFrameShape(QFrame::NoFrame);
    m_suraList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_suraList->setUniformItemSizes(true);
    m_suraList->setAlternatingRowColors(false);
    m_suraList->setItemDelegate(new SuraDelegate(m_suraList));
    m_suraList->setAccessibleName(tr("Суры Корана"));
    m_suraList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_suraList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    useSidebarBackground(m_suraList);
    layout->addWidget(m_suraList, 1);

    m_suraEmpty = Ui::mutedLabel(tr("Ничего не найдено"), m_quranPage);
    m_suraEmpty->setAlignment(Qt::AlignCenter);
    m_suraEmpty->setVisible(false);
    layout->addWidget(m_suraEmpty, 1);

    m_suraCount = Ui::mutedLabel({}, m_quranPage);
    m_suraCount->setFont(Ui::scaledFont(m_suraCount->font(), 0.85));
    layout->addWidget(m_suraCount);

    connect(m_suraSearch, &QLineEdit::textChanged, this, &Sidebar::filterSuras);
    connect(m_nameMode, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_updating) {
            return;
        }
        const int selected = m_suraList->currentItem()
                                 ? m_suraList->currentItem()->data(IdRole).toInt()
                                 : 1;
        m_data.setPref(QStringLiteral("qo_suralisttype"),
                       index == 2 ? QStringLiteral("arabic")
                       : index == 1 ? QStringLiteral("translit")
                                    : QStringLiteral("russian"));
        refreshSuraList();
        if (selected > 0) {
            setActiveSura(selected);
        }
    });
    connect(m_suraList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                if (m_updating || !current) {
                    return;
                }
                const int number = current->data(IdRole).toInt();
                if (number > 0) {
                    emit suraActivated(number);
                }
            });

    refreshSuraList();
}

void Sidebar::buildHadithPage() {
    auto *layout = new QVBoxLayout(m_hadithPage);
    layout->setContentsMargins(Ui::Metrics::pageMargin(), Ui::Metrics::smallSpacing(),
                               Ui::Metrics::pageMargin(), Ui::Metrics::smallSpacing());
    layout->setSpacing(Ui::Metrics::smallSpacing());

    auto *caption = Ui::captionLabel(tr("Сборники"), m_hadithPage);
    layout->addWidget(caption);

    m_bookSearch = railSearch(m_hadithPage, tr("Название или автор…"),
                              tr("Поиск сборника"));
    layout->addWidget(m_bookSearch);

    m_bookList = new QListWidget(m_hadithPage);
    m_bookList->setObjectName(QStringLiteral("bookRail"));
    m_bookList->setFrameShape(QFrame::NoFrame);
    m_bookList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_bookList->setUniformItemSizes(true);
    m_bookList->setAlternatingRowColors(false);
    m_bookList->setItemDelegate(new BookDelegate(m_bookList));
    m_bookList->setAccessibleName(tr("Сборники хадисов"));
    m_bookList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_bookList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    useSidebarBackground(m_bookList);
    layout->addWidget(m_bookList, 1);

    m_bookEmpty = Ui::mutedLabel(tr("Ничего не найдено"), m_hadithPage);
    m_bookEmpty->setAlignment(Qt::AlignCenter);
    m_bookEmpty->setVisible(false);
    layout->addWidget(m_bookEmpty, 1);

    m_bookCount = Ui::mutedLabel({}, m_hadithPage);
    m_bookCount->setFont(Ui::scaledFont(m_bookCount->font(), 0.85));
    layout->addWidget(m_bookCount);

    connect(m_bookSearch, &QLineEdit::textChanged, this, &Sidebar::filterBooks);
    connect(m_bookList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                if (m_updating || !current) {
                    return;
                }
                const QString id = current->data(IdRole).toString();
                if (!id.isEmpty()) {
                    emit collectionActivated(id);
                }
            });

    refreshBookList();
}

void Sidebar::refreshSuraList() {
    const QSignalBlocker blocker(m_suraList);
    m_updating = true;
    m_suraList->clear();

    const int mode = m_nameMode->currentIndex();
    const bool arabic = mode == 2;
    const QJsonArray metas = m_data.quranMeta();
    for (const QJsonValue &value : metas) {
        const QJsonObject sura = value.toObject();
        const int number = sura.value(QStringLiteral("n")).toInt();
        const QString ru = valueOr(sura, "ru_name");
        const QString translit = valueOr(sura, "tr_name");
        const QString ar = valueOr(sura, "ar_name");
        const QString name = arabic
                                 ? (ar.isEmpty() ? ru : ar)
                                 : (mode == 1 ? (translit.isEmpty() ? ru : translit) : ru);
        const int ayats = sura.value(QStringLiteral("ayats")).toInt();

        auto *item = new QListWidgetItem(name, m_suraList);
        item->setData(IdRole, number);
        item->setData(NameRole, name);
        item->setData(CountRole, Ui::Text::number(ayats));
        item->setData(ArabicRole, arabic);
        item->setData(SearchRole,
                      QStringLiteral("%1 %2 %3 %4 %5")
                          .arg(number)
                          .arg(ru, translit, ar, valueOr(sura, "type")));
        item->setToolTip(tr("%1 · сура %2 · %3 %4")
                             .arg(name)
                             .arg(number)
                             .arg(ayats)
                             .arg(Ui::Text::plural(ayats, tr("аят"), tr("аята"),
                                                   tr("аятов"))));
    }
    if (m_suraList->count() > 0) {
        m_suraList->setCurrentRow(0);
    }
    m_updating = false;
    filterSuras();
}

void Sidebar::refreshBookList() {
    const QSignalBlocker blocker(m_bookList);
    m_updating = true;
    m_bookList->clear();

    const QJsonArray collections =
        m_data.hadithMeta().value(QStringLiteral("collections")).toArray();
    for (const QJsonValue &value : collections) {
        const QJsonObject collection = value.toObject();
        const QString id = valueOr(collection, "id");
        const QString name = valueOr(collection, "name_ru", id);
        const QString author = valueOr(collection, "author_ru");
        const int count = collection.value(QStringLiteral("hadiths_count")).toInt();
        const bool hasRussian = collection.value(QStringLiteral("has_russian")).toBool();

        auto *item = new QListWidgetItem(name, m_bookList);
        item->setData(IdRole, id);
        item->setData(NameRole, name);
        item->setData(CountRole, Ui::Text::number(count));
        item->setData(SubtitleRole,
                      QStringLiteral("%1 · %2")
                          .arg(author, hasRussian ? tr("арабский и русский")
                                                  : tr("арабский текст")));
        item->setData(SearchRole,
                      QStringLiteral("%1 %2 %3 %4 %5")
                          .arg(id, name, author, valueOr(collection, "name_en"),
                               valueOr(collection, "name_ar")));
        item->setToolTip(tr("%1\n%2\n%3 · %4")
                             .arg(name, author)
                             .arg(Ui::Text::number(count))
                             .arg(hasRussian ? tr("арабский и русский")
                                             : tr("арабский текст")));
    }
    if (m_bookList->count() > 0) {
        m_bookList->setCurrentRow(0);
    }
    m_updating = false;
    filterBooks();
}

void Sidebar::filterSuras() {
    const QString query = m_suraSearch->text().trimmed();
    const int selected = m_suraList->currentItem()
                             ? m_suraList->currentItem()->data(IdRole).toInt()
                             : 0;
    const QSignalBlocker blocker(m_suraList);
    m_updating = true;
    int visible = 0;
    for (int row = 0; row < m_suraList->count(); ++row) {
        QListWidgetItem *item = m_suraList->item(row);
        const bool match = query.isEmpty()
                           || item->data(SearchRole)
                                  .toString()
                                  .contains(query, Qt::CaseInsensitive);
        item->setHidden(!match);
        visible += match ? 1 : 0;
    }
    m_updating = false;
    m_suraList->setVisible(visible > 0);
    m_suraEmpty->setVisible(visible == 0);
    if (selected > 0) {
        setActiveSura(selected);
    }
    m_suraCount->setText(
        query.isEmpty()
            ? tr("%1 %2").arg(Ui::Text::number(m_suraList->count()))
                  .arg(Ui::Text::plural(m_suraList->count(), tr("сура"), tr("суры"),
                                        tr("сур")))
            : tr("%1 из %2").arg(Ui::Text::number(visible))
                  .arg(Ui::Text::number(m_suraList->count())));
}

void Sidebar::filterBooks() {
    const QString query = m_bookSearch->text().trimmed();
    const QString selected = m_bookList->currentItem()
                                 ? m_bookList->currentItem()->data(IdRole).toString()
                                 : QString();
    const QSignalBlocker blocker(m_bookList);
    m_updating = true;
    int visible = 0;
    for (int row = 0; row < m_bookList->count(); ++row) {
        QListWidgetItem *item = m_bookList->item(row);
        const bool match = query.isEmpty()
                           || item->data(SearchRole)
                                  .toString()
                                  .contains(query, Qt::CaseInsensitive);
        item->setHidden(!match);
        visible += match ? 1 : 0;
    }
    m_updating = false;
    m_bookList->setVisible(visible > 0);
    m_bookEmpty->setVisible(visible == 0);
    if (!selected.isEmpty()) {
        setActiveCollection(selected);
    }
    m_bookCount->setText(
        query.isEmpty()
            ? tr("%1 %2").arg(Ui::Text::number(m_bookList->count()))
                  .arg(Ui::Text::plural(m_bookList->count(), tr("сборник"),
                                        tr("сборника"), tr("сборников")))
            : tr("%1 из %2").arg(Ui::Text::number(visible))
                  .arg(Ui::Text::number(m_bookList->count())));
}

void Sidebar::setSection(Section section) {
    selectNavItem(section);
    showContext(section);
}

void Sidebar::selectNavItem(Section section) {
    m_updating = true;
    const QString target = QString::number(static_cast<int>(section));
    for (int row = 0; row < m_nav->count(); ++row) {
        QListWidgetItem *item = m_nav->item(row);
        if (item->data(IdRole).toString() == target) {
            m_nav->setCurrentItem(item);
            break;
        }
    }
    m_updating = false;
}

void Sidebar::showContext(Section section) {
    if (section == Section::Quran) {
        m_context->setCurrentWidget(m_quranPage);
    } else if (section == Section::Hadith) {
        m_context->setCurrentWidget(m_hadithPage);
    } else {
        m_context->setCurrentWidget(m_emptyPage);
    }
}

void Sidebar::setActiveSura(int number) {
    m_updating = true;
    for (int row = 0; row < m_suraList->count(); ++row) {
        QListWidgetItem *item = m_suraList->item(row);
        if (item->data(IdRole).toInt() == number) {
            m_suraList->setCurrentItem(item);
            m_suraList->scrollToItem(item, QAbstractItemView::PositionAtCenter);
            break;
        }
    }
    m_updating = false;
}

void Sidebar::setActiveCollection(const QString &id) {
    m_updating = true;
    for (int row = 0; row < m_bookList->count(); ++row) {
        QListWidgetItem *item = m_bookList->item(row);
        if (item->data(IdRole).toString() == id) {
            m_bookList->setCurrentItem(item);
            m_bookList->scrollToItem(item, QAbstractItemView::PositionAtCenter);
            break;
        }
    }
    m_updating = false;
}

void Sidebar::focusSearch() {
    if (m_context->currentWidget() == m_quranPage) {
        m_suraSearch->setFocus();
        m_suraSearch->selectAll();
    } else if (m_context->currentWidget() == m_hadithPage) {
        m_bookSearch->setFocus();
        m_bookSearch->selectAll();
    }
}
