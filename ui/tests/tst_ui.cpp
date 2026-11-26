#include "MainWindow.h"
#include "Common.h"
#include "Navigation.h"
#include "namaz/StepPlayer.h"
#include "reader/ReaderDetailPage.h"

#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QTextBrowser>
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

    static QListView *reader(QWidget &window, const QString &name)
    {
        return window.findChild<QListView *>(name);
    }

    static void clickFirstRow(QListView *view)
    {
        const QModelIndex index = view->model()->index(0, 0);
        const QRect rect = view->visualRect(index);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          rect.center());
    }

private slots:
    void quranReaderAndSearch()
    {
        MainWindow window;
        window.show();
        window.openSura(1);
        QTest::qWait(80);

        QListView *view = reader(window, QStringLiteral("quranReader"));
        QVERIFY(view);
        QCOMPARE(view->model()->rowCount(), 7);

        QLineEdit *search = searchWithPlaceholder(window, QStringLiteral("Поиск аята"));
        QVERIFY(search);
        search->setText(QStringLiteral("Аллах"));
        QTest::qWait(50);
        QVERIFY(view->model()->rowCount() < 7);
        search->clear();
        QTest::qWait(30);
        QCOMPARE(view->model()->rowCount(), 7);

        window.openSura(2);
        QTest::qWait(80);
        QCOMPARE(view->model()->rowCount(), 286);

        clickFirstRow(view);
        QTest::qWait(50);
        auto *detail = window.findChild<ReaderDetailPage *>(QStringLiteral("quranDetail"));
        QVERIFY(detail);
        QVERIFY(detail->isVisible());
        QVERIFY(detail->browser()->toPlainText().contains(QStringLiteral("Арабский текст")));
    }

    void quranEmptyStateIsActionable()
    {
        MainWindow window;
        window.show();
        window.openSura(1);
        QTest::qWait(80);

        QLineEdit *search = searchWithPlaceholder(window, QStringLiteral("Поиск аята"));
        QVERIFY(search);
        search->setText(QStringLiteral("нет такого текста"));
        QTest::qWait(50);
        auto *empty = window.findChild<Ui::EmptyState *>(QStringLiteral("quranEmpty"));
        QVERIFY(empty);
        QVERIFY(empty->isVisible());
    }

    void hadithReaderAndSearch()
    {
        MainWindow window;
        window.show();
        window.openCollection(QStringLiteral("nawawi"));
        QTest::qWait(80);

        auto *overview = window.findChild<QListWidget *>(QStringLiteral("hadithOverview"));
        QVERIFY(overview);
        QVERIFY(overview->count() > 0);

        window.openChapter(1);
        QTest::qWait(80);
        QListView *view = reader(window, QStringLiteral("hadithReader"));
        QVERIFY(view);
        QVERIFY(view->model()->rowCount() > 0);

        QLineEdit *search = searchWithPlaceholder(window, QStringLiteral("Поиск в сборнике"));
        QVERIFY(search);
        search->setText(QStringLiteral("Аллах"));
        QTest::qWait(500);
        QVERIFY(view->model()->rowCount() > 0);

        clickFirstRow(view);
        QTest::qWait(50);
        auto *detail = window.findChild<ReaderDetailPage *>(QStringLiteral("hadithDetail"));
        QVERIFY(detail);
        QVERIFY(detail->isVisible());
    }

    void hadithReadAll()
    {
        MainWindow window;
        window.show();
        window.openCollection(QStringLiteral("bukhari"));
        QTest::qWait(80);
        QPushButton *readAll = nullptr;
        for (QPushButton *button : window.findChildren<QPushButton *>()) {
            if (button->text() == QStringLiteral("Читать весь сборник")) {
                readAll = button;
                break;
            }
        }
        QVERIFY(readAll);
        readAll->click();
        QTest::qWait(100);
        QListView *view = reader(window, QStringLiteral("hadithReader"));
        QVERIFY(view);
        QVERIFY(view->model()->rowCount() >= 40);
        QVERIFY(view->model()->canFetchMore({}));
    }


    void quranResizeRelayoutsRows()
    {
        MainWindow window;
        window.show();
        window.resize(1180, 780);
        window.openSura(2);
        QTest::qWait(120);

        QListView *view = reader(window, QStringLiteral("quranReader"));
        QVERIFY(view);
        QCOMPARE(view->resizeMode(), QListView::Adjust);

        window.resize(820, 560);
        QTest::qWait(200);
        for (int row = 0; row < 12; ++row) {
            const QModelIndex index = view->model()->index(row, 0);
            QVERIFY(view->visualRect(index).height() > 0);
            QCOMPARE(view->visualRect(index).height(),
                     view->sizeHintForIndex(index).height());
        }
    }

    void namazPages()
    {
        MainWindow window;
        window.show();

        window.openSection(Section::NamazPositions);
        QTest::qWait(60);
        QListWidget *positions = nullptr;
        for (QListWidget *list : window.findChildren<QListWidget *>()) {
            if (list->viewMode() == QListView::IconMode) {
                positions = list;
                break;
            }
        }
        QVERIFY(positions);
        QCOMPARE(positions->count(), 9);
        QCOMPARE(positions->item(5)->text(), QStringLiteral("Ташаххуд"));

        window.openPrayer(QStringLiteral("fajr"));
        QTest::qWait(60);
        auto *player = window.findChild<StepPlayer *>();
        QVERIFY(player);
        player->setFocus();
        QTest::keyClick(player, Qt::Key_Right);
        QTest::qWait(30);
        bool advanced = false;
        for (QLabel *label : player->findChildren<QLabel *>()) {
            if (label->text().startsWith(QStringLiteral("Шаг 2 из"))) {
                advanced = true;
                break;
            }
        }
        QVERIFY(advanced);

        window.openSection(Section::NamazTaharat);
        QTest::qWait(60);
        QVERIFY(player->findChildren<QLabel *>().size() > 0);
        QCOMPARE(window.windowTitle(), QStringLiteral("Омовение — Исламская библиотека"));
    }

    void aboutSection()
    {
        MainWindow window;
        window.show();
        window.openAboutSection(1);
        QTest::qWait(60);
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
