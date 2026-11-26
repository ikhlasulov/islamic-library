#pragma once

#include "Core.h"
#include "DataStore.h"
#include "Navigation.h"

#include <QMainWindow>

class QAction;
class QLabel;
class QStackedWidget;
class QToolButton;
class Sidebar;
class QuranView;
class HadithView;
class NamazView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    void openSection(Section section);
    void openSura(int number);
    void openCollection(const QString &id);
    void openPrayer(const QString &key);
    void openChapter(int id);
    void openAboutSection(int index);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildActions();
    void buildMenus();
    void buildCentral();
    void connectViews();
    void restoreState();
    void saveState();
    void switchSection(Section section);
    void focusSearch();
    void updateSectionTitle();
    void setSidebarVisible(bool visible);
    void showAbout();

    Core m_core;
    DataStore m_data;

    Sidebar *m_sidebar = nullptr;
    QStackedWidget *m_stack = nullptr;
    QuranView *m_quran = nullptr;
    HadithView *m_hadith = nullptr;
    NamazView *m_namaz = nullptr;

    QLabel *m_headerTitle = nullptr;
    QToolButton *m_sidebarToggle = nullptr;
    QAction *m_toggleSidebar = nullptr;
    QAction *m_find = nullptr;

    Section m_section = Section::Quran;
    int m_activeSura = 1;
    QString m_activeCollection = QStringLiteral("bukhari");
};
