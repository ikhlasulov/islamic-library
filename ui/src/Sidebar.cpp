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
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>

namespace {

QString valueOr(const QJsonObject &object, const char *key, const QString &fallback = {}) {
    const auto value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : fallback;
}

QLabel *captionLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setFont(Ui::scaledFont(label->font(), 0.9, true));
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

} // namespace

Sidebar::Sidebar(DataStore &data, QWidget *parent) : QWidget(parent), m_data(data) {
    setMinimumWidth(Ui::Metrics::gridUnit() * 12);
    setMaximumWidth(Ui::Metrics::gridUnit() * 20);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    buildNavigation(layout);
    buildContext(layout);
}

void Sidebar::addSectionItem(const QString &title) {
    auto *item = new QListWidgetItem(title, m_nav);
    item->setFlags(Qt::NoItemFlags);
    item->setFont(Ui::scaledFont(m_nav->font(), 0.9, true));
    item->setForeground(QBrush(QApplication::palette().color(QPalette::PlaceholderText)));
    item->setData(Qt::UserRole, -1);
    item->setSizeHint(QSize(0, QFontMetrics(item->font()).height()
                                  + 2 * Ui::Metrics::smallSpacing()));
}

void Sidebar::addNavigationItem(const QString &title, Section section,
                                const QIcon &sectionIcon) {
    auto *item = new QListWidgetItem(sectionIcon, title, m_nav);
    item->setData(Qt::UserRole, static_cast<int>(section));
    item->setSizeHint(QSize(0, QFontMetrics(m_nav->font()).height()
                                  + 2 * Ui::Metrics::mediumSpacing()));
}

void Sidebar::buildNavigation(QVBoxLayout *layout) {
    m_nav = new QListWidget(this);
    m_nav->setFrameShape(QFrame::NoFrame);
    m_nav->setSelectionMode(QAbstractItemView::SingleSelection);
    m_nav->setUniformItemSizes(false);
    m_nav->setIconSize(QSize(22, 22));
    m_nav->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setAccessibleName(tr("Разделы библиотеки"));
    m_nav->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_nav->setContentsMargins(0, Ui::Metrics::smallSpacing(), 0, Ui::Metrics::smallSpacing());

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
                const QVariant data = current->data(Qt::UserRole);
                if (!data.isValid() || data.toInt() < 0) {
                    return;
                }
                emit sectionActivated(static_cast<Section>(data.toInt()));
            });
    layout->addWidget(m_nav);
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

    layout->addWidget(captionLabel(tr("Суры"), m_quranPage));

    m_suraSearch = new QLineEdit(m_quranPage);
    m_suraSearch->setPlaceholderText(tr("Поиск суры"));
    m_suraSearch->setClearButtonEnabled(true);
    m_suraSearch->setAccessibleName(tr("Поиск суры"));
    layout->addWidget(m_suraSearch);

    m_nameMode = new QComboBox(m_quranPage);
    m_nameMode->addItem(tr("По-русски"));
    m_nameMode->addItem(tr("Транслитерация"));
    m_nameMode->addItem(tr("По-арабски"));
    m_nameMode->setAccessibleName(tr("Отображение названий сур"));
    const QString storedMode = m_data.pref(QStringLiteral("qo_suralisttype"),
                                           QStringLiteral("russian"));
    m_nameMode->setCurrentIndex(storedMode == QLatin1String("arabic")      ? 2
                                : storedMode == QLatin1String("translit") ? 1
                                                                          : 0);
    layout->addWidget(m_nameMode);

    m_suraList = new QListWidget(m_quranPage);
    m_suraList->setFrameShape(QFrame::NoFrame);
    m_suraList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_suraList->setUniformItemSizes(false);
    m_suraList->setAlternatingRowColors(false);
    m_suraList->setAccessibleName(tr("Список сур"));
    layout->addWidget(m_suraList, 1);

    m_suraCount = Ui::mutedLabel({}, m_quranPage);
    m_suraCount->setFont(Ui::scaledFont(m_suraCount->font(), 0.85));
    layout->addWidget(m_suraCount);

    connect(m_suraSearch, &QLineEdit::textChanged, this, &Sidebar::filterSuras);
    connect(m_nameMode, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_updating) {
            return;
        }
        const int selected = m_suraList->currentItem()
                                 ? m_suraList->currentItem()->data(Qt::UserRole).toInt()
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
                const int number = current->data(Qt::UserRole).toInt();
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

    layout->addWidget(captionLabel(tr("Сборники"), m_hadithPage));

    m_bookSearch = new QLineEdit(m_hadithPage);
    m_bookSearch->setPlaceholderText(tr("Поиск сборника"));
    m_bookSearch->setClearButtonEnabled(true);
    m_bookSearch->setAccessibleName(tr("Поиск сборника"));
    layout->addWidget(m_bookSearch);

    m_bookList = new QListWidget(m_hadithPage);
    m_bookList->setFrameShape(QFrame::NoFrame);
    m_bookList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_bookList->setUniformItemSizes(true);
    m_bookList->setWordWrap(false);
    m_bookList->setAccessibleName(tr("Список сборников"));
    layout->addWidget(m_bookList, 1);

    m_bookCount = Ui::mutedLabel({}, m_hadithPage);
    m_bookCount->setFont(Ui::scaledFont(m_bookCount->font(), 0.85));
    layout->addWidget(m_bookCount);

    connect(m_bookSearch, &QLineEdit::textChanged, this, &Sidebar::filterBooks);
    connect(m_bookList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                if (m_updating || !current) {
                    return;
                }
                const QString id = current->data(Qt::UserRole).toString();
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
    const QFont itemFont = arabic ? Ui::arabicFont(1.10) : QApplication::font();
    const int rowHeight = QFontMetrics(itemFont).height() + 2 * Ui::Metrics::smallSpacing();
    const QJsonArray metas = m_data.quranMeta();
    for (const QJsonValue &value : metas) {
        const QJsonObject sura = value.toObject();
        const int number = sura.value(QStringLiteral("n")).toInt();
        const QString ru = valueOr(sura, "ru_name");
        const QString translit = valueOr(sura, "tr_name");
        const QString ar = valueOr(sura, "ar_name");
        const QString name = arabic ? (ar.isEmpty() ? ru : ar) : (mode == 1 ? translit : ru);
        const int ayats = sura.value(QStringLiteral("ayats")).toInt();

        auto *item = new QListWidgetItem(
            QStringLiteral("%1 · %2 · %3")
                .arg(Ui::Text::number(number), name, Ui::Text::number(ayats)),
            m_suraList);
        item->setData(Qt::UserRole, number);
        item->setData(Qt::UserRole + 1,
                      QStringLiteral("%1 %2 %3 %4 %5")
                          .arg(number)
                          .arg(ru, translit, ar, valueOr(sura, "type")));
        item->setToolTip(tr("%1 · сура %2 · %3 аятов")
                             .arg(name)
                             .arg(number)
                             .arg(ayats));
        item->setFont(itemFont);
        item->setSizeHint(QSize(0, rowHeight));
        item->setTextAlignment(arabic ? (Qt::AlignRight | Qt::AlignVCenter)
                                      : (Qt::AlignLeft | Qt::AlignVCenter));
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
    const int rowHeight = 2 * QFontMetrics(QApplication::font()).lineSpacing()
                          + 2 * Ui::Metrics::smallSpacing();
    for (const QJsonValue &value : collections) {
        const QJsonObject collection = value.toObject();
        const QString id = valueOr(collection, "id");
        const QString name = valueOr(collection, "name_ru", id);
        const QString author = valueOr(collection, "author_ru");
        const int count = collection.value(QStringLiteral("hadiths_count")).toInt();
        const bool hasRussian = collection.value(QStringLiteral("has_russian")).toBool();

        auto *item = new QListWidgetItem(
            QStringLiteral("%1\n%2 · %3 %4")
                .arg(name, author)
                .arg(count)
                .arg(Ui::Text::plural(count, tr("хадис"), tr("хадиса"),
                                      tr("хадисов"))),
            m_bookList);
        item->setSizeHint(QSize(0, rowHeight));
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1,
                      QStringLiteral("%1 %2 %3 %4 %5")
                          .arg(id, name, author, valueOr(collection, "name_en"),
                               valueOr(collection, "name_ar")));
        item->setToolTip(tr("%1\n%2\n%3 хадисов · %4")
                             .arg(name, author)
                             .arg(count)
                             .arg(hasRussian ? tr("арабский и русский")
                                             : tr("арабский текст")));
    }
    m_updating = false;
    filterBooks();
}

void Sidebar::filterSuras() {
    const QString query = m_suraSearch->text().trimmed();
    int visible = 0;
    for (int row = 0; row < m_suraList->count(); ++row) {
        QListWidgetItem *item = m_suraList->item(row);
        const bool match = query.isEmpty()
                           || item->data(Qt::UserRole + 1)
                                  .toString()
                                  .contains(query, Qt::CaseInsensitive);
        item->setHidden(!match);
        visible += match ? 1 : 0;
    }
    m_suraCount->setText(query.isEmpty()
                             ? tr("%1 сур").arg(m_suraList->count())
                             : tr("%1 из %2").arg(visible).arg(m_suraList->count()));
}

void Sidebar::filterBooks() {
    const QString query = m_bookSearch->text().trimmed();
    int visible = 0;
    for (int row = 0; row < m_bookList->count(); ++row) {
        QListWidgetItem *item = m_bookList->item(row);
        const bool match = query.isEmpty()
                           || item->data(Qt::UserRole + 1)
                                  .toString()
                                  .contains(query, Qt::CaseInsensitive);
        item->setHidden(!match);
        visible += match ? 1 : 0;
    }
    m_bookCount->setText(query.isEmpty()
                             ? tr("%1 сборников").arg(m_bookList->count())
                             : tr("%1 из %2").arg(visible).arg(m_bookList->count()));
}

void Sidebar::setSection(Section section) {
    selectNavItem(section);
    showContext(section);
}

void Sidebar::selectNavItem(Section section) {
    m_updating = true;
    const int target = static_cast<int>(section);
    for (int row = 0; row < m_nav->count(); ++row) {
        QListWidgetItem *item = m_nav->item(row);
        if (item->data(Qt::UserRole).toInt() == target
            && item->data(Qt::UserRole).isValid()) {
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
        if (item->data(Qt::UserRole).toInt() == number) {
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
        if (item->data(Qt::UserRole).toString() == id) {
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
