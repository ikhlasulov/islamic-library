#include "MainWindow.h"

#include "Common.h"
#include "Navigation.h"
#include "namaz/StepPlayer.h"

#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QtTest>

class TestUi : public QObject {
    Q_OBJECT

private:
    static QLineEdit *searchWithPlaceholder(QWidget &window, const QString &text)
    {
        for (QLineEdit *edit : window.findChildren<QLineEdit *>()) {
            if (edit->placeholderText() == text) {
                return edit;
            }
        }
        return nullptr;
    }

    static QToolButton *toolButtonWithText(QWidget &window, const QString &text)
    {
        for (QToolButton *button : window.findChildren<QToolButton *>()) {
            if (button->text() == text && button->isVisible()) {
                return button;
            }
        }
        return nullptr;
    }

    static QPushButton *pushButtonWithText(QWidget &window, const QString &text)
    {
        for (QPushButton *button : window.findChildren<QPushButton *>()) {
            if (button->text() == text && button->isVisible()) {
                return button;
            }
        }
        return nullptr;
    }

    static QListView *listView(QWidget &window, const QString &name)
    {
        return window.findChild<QListView *>(name);
    }

    static void clickDetailOnFirstCard(QListView *view)
    {
        QVERIFY(view);
        const QModelIndex index = view->model()->index(0, 0);
        QVERIFY(index.isValid());
        const QRect rect = view->visualRect(index);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(rect.right() - 100, rect.top() + 35));
    }

    static int visibleCards(QWidget &window, const QString &name)
    {
        int count = 0;
        for (QWidget *card : window.findChildren<QWidget *>(name)) {
            if (card->isVisible()) {
                ++count;
            }
        }
        return count;
    }

    static Ui::Overlay *detailOverlay(QWidget &window)
    {
        return window.findChild<Ui::Overlay *>(QStringLiteral("detailOverlay"));
    }

    static void closeDetailOverlay(QWidget &window)
    {
        if (Ui::Overlay *overlay = detailOverlay(window)) {
            overlay->closeOverlay();
            QTest::qWait(20);
        }
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("io.github.ikhlasulov"));
        QCoreApplication::setApplicationName(QStringLiteral("Islamic Library Tests"));
        QSettings settings;
        settings.clear();
    }

    void quranReaderAndSearch()
    {
        MainWindow window;
        window.show();
        window.openSura(1);
        QTest::qWait(150);

        QListView *view = listView(window, QStringLiteral("quranReader"));
        QVERIFY(view);
        QCOMPARE(view->model()->rowCount(), 7);

        QLineEdit *search =
            searchWithPlaceholder(window, QStringLiteral("Найти аят…"));
        QVERIFY(search);
        search->setText(QStringLiteral("Аллах"));
        QTest::qWait(120);
        QVERIFY(view->model()->rowCount() < 7);
        search->clear();
        QTest::qWait(120);
        QCOMPARE(view->model()->rowCount(), 7);

        window.openSura(2);
        QTest::qWait(250);
        QCOMPARE(view->model()->rowCount(), 40);

        clickDetailOnFirstCard(view);
        QTest::qWait(150);
        Ui::Overlay *overlay = detailOverlay(window);
        QVERIFY(overlay);
        QVERIFY(overlay->isVisible());
        auto *title = overlay->findChild<QLabel *>(QStringLiteral("detailTitle"));
        QVERIFY(title);
        QVERIFY(title->text().startsWith(QStringLiteral("Корова")));
        closeDetailOverlay(window);
    }

    void quranEmptyStateIsActionable()
    {
        MainWindow window;
        window.show();
        window.openSura(1);
        QTest::qWait(120);

        QLineEdit *search =
            searchWithPlaceholder(window, QStringLiteral("Найти аят…"));
        QVERIFY(search);
        search->setText(QStringLiteral("нет такого текста"));
        QTest::qWait(80);
        auto *empty = window.findChild<Ui::EmptyState *>(QStringLiteral("quranEmpty"));
        QVERIFY(empty);
        QVERIFY(empty->isVisible());
    }

    void quranResizeRelayoutsCards()
    {
        MainWindow window;
        window.show();
        window.resize(1180, 780);
        window.openSura(2);
        QTest::qWait(250);

        QListView *view = listView(window, QStringLiteral("quranReader"));
        QVERIFY(view);
        QCOMPARE(view->model()->rowCount(), 40);
        const int wide = view->viewport()->width();
        const QModelIndex first = view->model()->index(0, 0);
        QVERIFY(view->visualRect(first).height() > 0);

        window.resize(900, 620);
        QTest::qWait(350);
        QVERIFY(view->viewport()->width() < wide);
        QCOMPARE(view->model()->rowCount(), 40);
        QVERIFY(view->visualRect(first).height() > 0);
    }

    void hadithReaderAndSearch()
    {
        MainWindow window;
        window.show();
        window.openCollection(QStringLiteral("nawawi"));
        QTest::qWait(200);

        QListView *overview = listView(window, QStringLiteral("hadithOverview"));
        QVERIFY(overview);
        QVERIFY(overview->model()->rowCount() > 0);
        const QModelIndex chapter = overview->model()->index(0, 0);
        QTest::mouseClick(overview->viewport(), Qt::LeftButton, Qt::NoModifier,
                          overview->visualRect(chapter).center());
        QTest::qWait(500);

        QListView *reader = listView(window, QStringLiteral("hadithReader"));
        QVERIFY(reader);
        QVERIFY(reader->model()->rowCount() > 0);

        QLineEdit *search = searchWithPlaceholder(
            window, QStringLiteral("Поиск в сборнике — введите слово или фразу…"));
        QVERIFY(search);
        search->setText(QStringLiteral("Аллах"));
        QTest::qWait(1000);
        QVERIFY(reader->model()->rowCount() > 0);

        clickDetailOnFirstCard(reader);
        QTest::qWait(150);
        Ui::Overlay *overlay = detailOverlay(window);
        QVERIFY(overlay);
        QVERIFY(overlay->isVisible());
        auto *title = overlay->findChild<QLabel *>(QStringLiteral("detailTitle"));
        QVERIFY(title);
        QVERIFY(title->text().contains(QStringLiteral("хадис №")));
        closeDetailOverlay(window);
    }

    void hadithReadAll()
    {
        MainWindow window;
        window.show();
        window.openCollection(QStringLiteral("bukhari"));
        QTest::qWait(200);

        QPushButton *readAll =
            pushButtonWithText(window, QStringLiteral("Читать весь сборник"));
        QVERIFY(readAll);
        readAll->click();
        QTest::qWait(600);

        QListView *reader = listView(window, QStringLiteral("hadithReader"));
        QVERIFY(reader);
        QCOMPARE(reader->model()->rowCount(), 35);

        bool foundMore = false;
        for (QPushButton *button : window.findChildren<QPushButton *>()) {
            if (button->text().startsWith(QStringLiteral("Показать ещё"))
                && button->isVisible()) {
                foundMore = true;
                break;
            }
        }
        QVERIFY(foundMore);
    }

    void namazPages()
    {
        MainWindow window;
        window.show();

        window.openSection(Section::NamazPositions);
        QTest::qWait(120);
        QCOMPARE(visibleCards(window, QStringLiteral("positionCard")), 9);

        bool foundTashahhud = false;
        for (QLabel *label : window.findChildren<QLabel *>()) {
            if (label->text() == QStringLiteral("Ташаххуд")) {
                foundTashahhud = true;
                break;
            }
        }
        QVERIFY(foundTashahhud);

        auto positions =
            window.findChildren<QPushButton *>(QStringLiteral("positionCard"));
        QVERIFY(!positions.isEmpty());
        positions.at(5)->click();
        QTest::qWait(120);
        Ui::Overlay *overlay = detailOverlay(window);
        QVERIFY(overlay);
        QVERIFY(overlay->isVisible());
        auto *title = overlay->findChild<QLabel *>(QStringLiteral("detailTitle"));
        QVERIFY(title);
        QCOMPARE(title->text(), QStringLiteral("Ташаххуд"));
        closeDetailOverlay(window);

        window.openPrayer(QStringLiteral("fajr"));
        QTest::qWait(120);
        auto *player = window.findChild<StepPlayer *>();
        QVERIFY(player);
        player->setFocus();
        QTest::keyClick(player, Qt::Key_Right);
        QTest::qWait(50);
        bool advanced = false;
        for (QLabel *label : player->findChildren<QLabel *>()) {
            if (label->text() == QStringLiteral("2 / 17")) {
                advanced = true;
                break;
            }
        }
        QVERIFY(advanced);

        window.openSection(Section::NamazTaharat);
        QTest::qWait(80);
        QVERIFY(window.windowTitle().startsWith(QStringLiteral("Намаз")));
    }

    void aboutSection()
    {
        MainWindow window;
        window.show();
        window.openAboutSection(1);
        QTest::qWait(120);
        bool found = false;
        for (QLabel *label : window.findChildren<QLabel *>()) {
            if (label->text() == QStringLiteral("Что такое намаз?")) {
                found = true;
                break;
            }
        }
        QVERIFY(found);
    }
};

QTEST_MAIN(TestUi)
#include "tst_ui.moc"
