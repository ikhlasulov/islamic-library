#include "Common.h"
#include "Core.h"
#include "DataStore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

class TestLibrary : public QObject {
    Q_OBJECT

private slots:
    void textHelpers()
    {
        QCOMPARE(Ui::Text::stripHtml(QStringLiteral("a<br>b</p>c")), QStringLiteral("a\nb\nc"));
        QCOMPARE(Ui::Text::cleanTranslation(QStringLiteral("текст ▾ ")), QStringLiteral("текст"));
        QCOMPARE(Ui::Text::plural(1, "аят", "аята", "аятов"), QStringLiteral("аят"));
        QCOMPARE(Ui::Text::plural(2, "аят", "аята", "аятов"), QStringLiteral("аята"));
        QCOMPARE(Ui::Text::plural(5, "аят", "аята", "аятов"), QStringLiteral("аятов"));
        QCOMPARE(Ui::Text::plural(11, "аят", "аята", "аятов"), QStringLiteral("аятов"));

        const auto segments = Ui::Text::parseTranslit(QStringLiteral("ab<u>cd</u>ef"));
        QCOMPARE(segments.size(), 3);
        QVERIFY(!segments.at(0).underline);
        QVERIFY(segments.at(1).underline);
        QCOMPARE(segments.at(1).text, QStringLiteral("cd"));
    }

    void dataStore()
    {
        const QString dir =
            qEnvironmentVariable("ISLAMIC_LIBRARY_DATA_DIR",
                                 QStringLiteral(ISLAMIC_LIBRARY_SOURCE_DIR "/assets/data"));
        QVERIFY2(!dir.isEmpty(), "data directory is not configured");

        Core core;
        QVERIFY(library_core_set_data_dir(core.handle(), dir.toUtf8().constData()) != 0);
        DataStore data(core);
        QVERIFY(data.ready());

        const QJsonArray metas = data.quranMeta();
        QCOMPARE(metas.size(), 114);
        QCOMPARE(metas.at(0).toObject().value("n").toInt(), 1);

        const QJsonObject sura = data.sura(1);
        QCOMPARE(sura.value("ayats").toArray().size(), 7);

        const QJsonObject collection = data.collection(QStringLiteral("nawawi"));
        QVERIFY(!collection.value("rows").toArray().isEmpty());
        QVERIFY(collection.value("hasRussian").toBool());

        const QJsonArray resolved = data.resolvePrayer(QStringLiteral("fajr"));
        QVERIFY(!resolved.isEmpty());
        QVERIFY(resolved.last().toObject().value("rakat").toString().startsWith(
            QStringLiteral("Ракаат")));
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
