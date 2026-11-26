#pragma once

#include "Navigation.h"

#include <QWidget>

class DataStore;
class QComboBox;
class QIcon;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QVBoxLayout;

/// The library navigation rail: brand, section list and the context list of
/// the active section (suras for the Quran, collections for the hadiths).
/// The structure mirrors the web version, drawn with stock Qt widgets.
class Sidebar : public QWidget {
    Q_OBJECT
public:
    explicit Sidebar(DataStore &data, QWidget *parent = nullptr);

    void setSection(Section section);
    void setActiveSura(int number);
    void setActiveCollection(const QString &id);
    void focusSearch();

signals:
    void sectionActivated(Section section);
    void suraActivated(int number);
    void collectionActivated(const QString &id);

private:
    void buildBrand(QVBoxLayout *layout);
    void buildNavigation(QVBoxLayout *layout);
    void buildContext(QVBoxLayout *layout);
    void buildQuranPage();
    void buildHadithPage();
    void addSectionItem(const QString &title);
    void addNavigationItem(const QString &title, Section section, const QIcon &icon);
    void refreshSuraList();
    void refreshBookList();
    void filterSuras();
    void filterBooks();
    void showContext(Section section);
    void selectNavItem(Section section);

    DataStore &m_data;
    QListWidget *m_nav = nullptr;
    QStackedWidget *m_context = nullptr;

    QLineEdit *m_suraSearch = nullptr;
    QComboBox *m_nameMode = nullptr;
    QListWidget *m_suraList = nullptr;
    QLabel *m_suraEmpty = nullptr;
    QLabel *m_suraCount = nullptr;
    QWidget *m_quranPage = nullptr;

    QLineEdit *m_bookSearch = nullptr;
    QListWidget *m_bookList = nullptr;
    QLabel *m_bookEmpty = nullptr;
    QLabel *m_bookCount = nullptr;
    QWidget *m_hadithPage = nullptr;
    QWidget *m_emptyPage = nullptr;

    bool m_updating = false;
};
