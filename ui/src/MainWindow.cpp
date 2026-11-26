#include "MainWindow.h"

#include "Common.h"
#include "hadith/HadithView.h"
#include "namaz/NamazView.h"
#include "quran/QuranView.h"
#include "Sidebar.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDockWidget>
#include <QIcon>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_data(m_core) {
    setWindowTitle(tr("Исламская библиотека"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/app.png")));
    setMinimumSize(Ui::Metrics::gridUnit() * 44, Ui::Metrics::gridUnit() * 30);
    resize(Ui::Metrics::gridUnit() * 66, Ui::Metrics::gridUnit() * 43);
    setDockNestingEnabled(false);

    const QString dataDir = DataStore::findDataDir();
    const bool ok = !dataDir.isEmpty()
                    && library_core_set_data_dir(m_core.handle(),
                                                 dataDir.toUtf8().constData()) != 0;
    if (!ok) {
        QMessageBox::critical(
            this, tr("Исламская библиотека"),
            tr("Не удалось найти данные приложения.\n\n"
               "Ожидался каталог с quran/meta.json и hadith/meta.json. "
               "Переменная ISLAMIC_LIBRARY_DATA_DIR задаёт его явно."));
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    }

    m_activeSura = qBound(1, m_data.intPref(QStringLiteral("qo_last_sura"), 1), 114);
    m_activeCollection =
        m_data.pref(QStringLiteral("hh_last_collection"), QStringLiteral("bukhari"));
    bool collectionExists = false;
    for (const QJsonValue &value :
         m_data.hadithMeta().value(QStringLiteral("collections")).toArray()) {
        if (value.toObject().value(QStringLiteral("id")).toString()
            == m_activeCollection) {
            collectionExists = true;
            break;
        }
    }
    if (!collectionExists) {
        m_activeCollection = QStringLiteral("bukhari");
    }
    buildActions();
    buildCentral();
    buildMenus();
    buildToolBar();
    connectViews();
    restoreState();

    m_quran->showSura(m_activeSura);
    m_sidebar->setActiveSura(m_activeSura);
    m_sidebar->setActiveCollection(m_activeCollection);
    switchSection(Section::Quran);
}

void MainWindow::openSection(Section section) {
    switchSection(section);
}

void MainWindow::openSura(int number) {
    switchSection(Section::Quran);
    m_quran->showSura(number);
    m_sidebar->setActiveSura(m_quran->suraNumber());
}

void MainWindow::openCollection(const QString &id) {
    m_activeCollection = id;
    switchSection(Section::Hadith);
    m_sidebar->setActiveCollection(id);
}

void MainWindow::openPrayer(const QString &key) {
    switchSection(Section::NamazPrayers);
    m_namaz->showPrayer(key);
}

void MainWindow::openChapter(int id) {
    switchSection(Section::Hadith);
    m_hadith->showChapter(id);
}

void MainWindow::openAboutSection(int index) {
    switchSection(Section::NamazAbout);
    m_namaz->showAboutSection(index);
}

void MainWindow::buildActions() {
    m_find = new QAction(tr("Найти"), this);
    m_find->setShortcut(QKeySequence::Find);
    m_find->setIcon(Ui::icon({QStringLiteral("edit-find")},
                             QApplication::style()->standardIcon(QStyle::SP_FileDialogContentsView)));
}

void MainWindow::buildMenus() {
    auto *fileMenu = menuBar()->addMenu(tr("&Файл"));
    auto *quit = fileMenu->addAction(Ui::icon({QStringLiteral("application-exit")}),
                                     tr("Выход"));
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *goMenu = menuBar()->addMenu(tr("&Переход"));
    auto addSection = [this, goMenu](const QString &text, Section section,
                                     const QIcon &sectionIcon,
                                     const QKeySequence &shortcut = {}) {
        auto *action = goMenu->addAction(sectionIcon, text);
        if (!shortcut.isEmpty()) {
            action->setShortcut(shortcut);
        }
        connect(action, &QAction::triggered, this,
                [this, section] { switchSection(section); });
    };
    addSection(tr("Коран"), Section::Quran,
               Ui::icon({QStringLiteral("bookmarks")}),
               QKeySequence(QStringLiteral("Ctrl+1")));
    addSection(tr("Хадисы"), Section::Hadith,
               Ui::icon({QStringLiteral("document-multiple")}),
               QKeySequence(QStringLiteral("Ctrl+2")));
    addSection(tr("Намаз"), Section::NamazPrayers,
               Ui::icon({QStringLiteral("chronometer")}),
               QKeySequence(QStringLiteral("Ctrl+3")));
    goMenu->addSeparator();
    addSection(tr("Омовение"), Section::NamazTaharat,
               Ui::icon({QStringLiteral("raindrop")}));
    addSection(tr("Позы намаза"), Section::NamazPositions,
               Ui::icon({QStringLiteral("user-identity")}));
    addSection(tr("О намазе"), Section::NamazAbout,
               Ui::icon({QStringLiteral("help-about")}));

    auto *viewMenu = menuBar()->addMenu(tr("&Вид"));
    viewMenu->addAction(m_toggleSidebar);
    viewMenu->addSeparator();
    viewMenu->addAction(m_find);

    auto *helpMenu = menuBar()->addMenu(tr("&Справка"));
    auto *about = helpMenu->addAction(Ui::icon({QStringLiteral("help-about")}),
                                      tr("О приложении"));
    connect(about, &QAction::triggered, this, &MainWindow::showAbout);

    connect(m_find, &QAction::triggered, this, &MainWindow::focusSearch);
}

void MainWindow::buildToolBar() {
    auto *toolbar = addToolBar(tr("Основная панель"));
    toolbar->setObjectName(QStringLiteral("mainToolBar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolbar->setIconSize(QSize(QApplication::style()->pixelMetric(QStyle::PM_ToolBarIconSize),
                               QApplication::style()->pixelMetric(QStyle::PM_ToolBarIconSize)));
    toolbar->addAction(m_toggleSidebar);
    toolbar->addSeparator();

    auto *spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addAction(m_find);
}

void MainWindow::buildCentral() {
    m_stack = new QStackedWidget(this);
    m_quran = new QuranView(m_data, m_stack);
    m_hadith = new HadithView(m_data, m_stack);
    m_namaz = new NamazView(m_data, m_stack);
    m_stack->addWidget(m_quran);
    m_stack->addWidget(m_hadith);
    m_stack->addWidget(m_namaz);
    setCentralWidget(m_stack);

    m_sidebar = new Sidebar(m_data, this);
    m_dock = new QDockWidget(tr("Навигация"), this);
    m_dock->setObjectName(QStringLiteral("navigationDock"));
    m_dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    m_dock->setWidget(m_sidebar);
    addDockWidget(Qt::LeftDockWidgetArea, m_dock);
    resizeDocks({m_dock}, {Ui::Metrics::gridUnit() * 14}, Qt::Horizontal);

    m_toggleSidebar = m_dock->toggleViewAction();
    m_toggleSidebar->setText(tr("Панель навигации"));
    m_toggleSidebar->setIcon(Ui::icon({QStringLiteral("view-split-left-right")},
                                      QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView)));
    m_toggleSidebar->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
}

void MainWindow::connectViews() {
    connect(m_sidebar, &Sidebar::sectionActivated, this, &MainWindow::switchSection);
    connect(m_sidebar, &Sidebar::suraActivated, this, [this](int number) {
        switchSection(Section::Quran);
        m_quran->showSura(number);
        m_sidebar->setActiveSura(number);
    });
    connect(m_sidebar, &Sidebar::collectionActivated, this, [this](const QString &id) {
        m_activeCollection = id;
        switchSection(Section::Hadith);
        m_sidebar->setActiveCollection(id);
    });

    connect(m_quran, &QuranView::suraChanged, this, [this](int number) {
        if (m_activeSura == number) {
            return;
        }
        m_activeSura = number;
        m_data.setPref(QStringLiteral("qo_last_sura"), number);
        m_sidebar->setActiveSura(number);
    });
    connect(m_hadith, &HadithView::collectionChanged, this, [this](const QString &id) {
        if (m_activeCollection == id) {
            return;
        }
        m_activeCollection = id;
        m_data.setPref(QStringLiteral("hh_last_collection"), id);
        m_sidebar->setActiveCollection(id);
    });
    connect(m_quran, &QuranView::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 4000); });
    connect(m_hadith, &HadithView::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 4000); });
    connect(m_namaz, &NamazView::prayersRequested, this,
            [this] { switchSection(Section::NamazPrayers); });
}

void MainWindow::switchSection(Section section) {
    m_section = section;
    m_sidebar->setSection(section);
    switch (section) {
    case Section::Quran:
        m_stack->setCurrentWidget(m_quran);
        m_sidebar->setActiveSura(m_activeSura);
        break;
    case Section::Hadith:
        if (m_hadith->collectionId() != m_activeCollection) {
            m_hadith->showCollection(m_activeCollection);
        }
        m_stack->setCurrentWidget(m_hadith);
        m_sidebar->setActiveCollection(m_activeCollection);
        break;
    case Section::NamazPrayers:
        m_namaz->showPrayers();
        m_stack->setCurrentWidget(m_namaz);
        break;
    case Section::NamazTaharat:
        m_namaz->showTaharat();
        m_stack->setCurrentWidget(m_namaz);
        break;
    case Section::NamazPositions:
        m_namaz->showPositions();
        m_stack->setCurrentWidget(m_namaz);
        break;
    case Section::NamazAbout:
        m_namaz->showAbout();
        m_stack->setCurrentWidget(m_namaz);
        break;
    }
    updateSectionTitle();
}

void MainWindow::updateSectionTitle() {
    QString title;
    switch (m_section) {
    case Section::Quran:
        title = tr("Коран");
        break;
    case Section::Hadith:
        title = tr("Хадисы");
        break;
    case Section::NamazPrayers:
        title = tr("Намаз");
        break;
    case Section::NamazTaharat:
        title = tr("Омовение");
        break;
    case Section::NamazPositions:
        title = tr("Позы намаза");
        break;
    case Section::NamazAbout:
        title = tr("О намазе");
        break;
    }
    m_find->setEnabled(m_section == Section::Quran || m_section == Section::Hadith);
    setWindowTitle(tr("%1 — Исламская библиотека").arg(title));
}

void MainWindow::focusSearch() {
    switch (m_section) {
    case Section::Quran:
        m_quran->focusSearch();
        break;
    case Section::Hadith:
        m_hadith->focusSearch();
        break;
    default:
        m_sidebar->focusSearch();
        break;
    }
}

void MainWindow::restoreState() {
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    const QByteArray state = settings.value(QStringLiteral("window/state")).toByteArray();
    if (!state.isEmpty()) {
        QMainWindow::restoreState(state);
    } else {
        const bool sidebarVisible =
            settings.value(QStringLiteral("window/sidebarVisible"), true).toBool();
        m_dock->setVisible(sidebarVisible);
    }
}

void MainWindow::saveState() {
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), QMainWindow::saveState());
}

void MainWindow::closeEvent(QCloseEvent *event) {
    saveState();
    QMainWindow::closeEvent(event);
}

void MainWindow::showAbout() {
    QMessageBox::about(
        this, tr("О приложении"),
        tr("<h3>Исламская библиотека %1</h3>"
           "<p>Коран с переводами и тафсиром, сборники хадисов и пошаговое "
           "обучение намазу.</p>"
           "<p>Все данные хранятся локально и работают без сети.</p>"
           "<p>Интерфейс: Qt 6 Widgets, системная тема KDE Plasma.<br>"
           "Ядро: Rust.</p>")
            .arg(m_data.version()));
}
