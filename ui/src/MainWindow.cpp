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
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_data(m_core) {
    setWindowTitle(tr("Исламская библиотека"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/app.png")));
    setMinimumSize(Ui::Metrics::gridUnit() * 44, Ui::Metrics::gridUnit() * 30);
    resize(Ui::Metrics::gridUnit() * 66, Ui::Metrics::gridUnit() * 43);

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

    m_toggleSidebar = new QAction(tr("Панель навигации"), this);
    m_toggleSidebar->setCheckable(true);
    m_toggleSidebar->setChecked(true);
    m_toggleSidebar->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
    m_toggleSidebar->setIcon(
        Ui::icon({QStringLiteral("view-split-left-right")},
                 QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView)));
    connect(m_toggleSidebar, &QAction::toggled, this, &MainWindow::setSidebarVisible);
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

void MainWindow::buildCentral() {
    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_sidebar = new Sidebar(m_data, central);
    m_sidebar->setFixedWidth(qMax(228, Ui::Metrics::gridUnit() * 13));
    root->addWidget(m_sidebar);

    auto *divider = new QFrame(central);
    divider->setFrameShape(QFrame::VLine);
    divider->setFrameShadow(QFrame::Sunken);
    root->addWidget(divider);
    divider->setObjectName(QStringLiteral("sidebarDivider"));

    auto *column = new QWidget(central);
    auto *columnLayout = new QVBoxLayout(column);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(0);

    auto *header = new QWidget(column);
    header->setObjectName(QStringLiteral("sectionHeader"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(Ui::Metrics::smallSpacing(), Ui::Metrics::smallSpacing(),
                                     Ui::Metrics::mediumSpacing(), Ui::Metrics::smallSpacing());
    headerLayout->setSpacing(Ui::Metrics::smallSpacing());

    m_sidebarToggle = new QToolButton(header);
    m_sidebarToggle->setDefaultAction(m_toggleSidebar);
    m_sidebarToggle->setAutoRaise(true);
    m_sidebarToggle->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_sidebarToggle->setIconSize(QSize(18, 18));
    headerLayout->addWidget(m_sidebarToggle);

    m_headerTitle = new QLabel(tr("Коран"), header);
    m_headerTitle->setFont(Ui::scaledFont(m_headerTitle->font(), 1.0, true));
    headerLayout->addWidget(m_headerTitle);
    headerLayout->addStretch(1);
    columnLayout->addWidget(header);

    auto *line = new QFrame(column);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    columnLayout->addWidget(line);

    m_stack = new QStackedWidget(column);
    m_quran = new QuranView(m_data, m_stack);
    m_hadith = new HadithView(m_data, m_stack);
    m_namaz = new NamazView(m_data, m_stack);
    m_stack->addWidget(m_quran);
    m_stack->addWidget(m_hadith);
    m_stack->addWidget(m_namaz);
    columnLayout->addWidget(m_stack, 1);

    root->addWidget(column, 1);
    setCentralWidget(central);
    statusBar()->setSizeGripEnabled(true);
    statusBar()->hide();
    connect(statusBar(), &QStatusBar::messageChanged, statusBar(),
            [this](const QString &message) {
                statusBar()->setVisible(!message.isEmpty());
            });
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
        } else {
            m_hadith->showOverview();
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
    default:
        title = tr("Намаз");
        break;
    }
    m_headerTitle->setText(title);
    m_find->setEnabled(m_section == Section::Quran || m_section == Section::Hadith);
    setWindowTitle(tr("%1 · Исламская библиотека").arg(title));
    m_toggleSidebar->setText(!m_sidebar->isHidden() ? tr("Скрыть панель")
                                                   : tr("Показать панель"));
    m_toggleSidebar->setToolTip(m_toggleSidebar->text());
}

void MainWindow::setSidebarVisible(bool visible) {
    if (m_sidebar) {
        m_sidebar->setVisible(visible);
    }
    if (auto *divider = findChild<QFrame *>(QStringLiteral("sidebarDivider"))) {
        divider->setVisible(visible);
    }
    if (m_toggleSidebar) {
        const QSignalBlocker blocker(m_toggleSidebar);
        m_toggleSidebar->setChecked(visible);
        m_toggleSidebar->setText(visible ? tr("Скрыть панель") : tr("Показать панель"));
        m_toggleSidebar->setToolTip(m_toggleSidebar->text());
    }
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
    const bool sidebarVisible =
        settings.value(QStringLiteral("window/sidebarVisible"), true).toBool();
    m_toggleSidebar->setChecked(sidebarVisible);
    setSidebarVisible(sidebarVisible);
}

void MainWindow::saveState() {
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/sidebarVisible"), !m_sidebar->isHidden());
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
