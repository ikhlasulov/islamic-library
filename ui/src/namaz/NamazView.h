#pragma once

#include "Common.h"
#include "namaz/StepPlayer.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QVector>
#include <QWidget>

class DataStore;
class QLabel;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;

class NamazView : public QWidget {
    Q_OBJECT
public:
    explicit NamazView(DataStore &data, QWidget *parent = nullptr);

    void showPrayers();
    void showPrayer(const QString &key);
    void showTaharat();
    void showPositions();
    void showAbout();
    void showAboutSection(int index);

signals:
    void prayersRequested();

private:
    void buildPrayersPage();
    void buildStepPage();
    void buildPositionsPage();
    void buildAboutPage();
    void buildPrayerCards();
    void openPosition(const QString &file, const QString &name,
                      const QString &description);
    void rebuildAboutDetail(int index);
    QVector<NamazStep> resolveSteps(const QString &key);
    QVector<NamazStep> taharatSteps() const;
    QString trKey(const QString &key, const QString &fallback = {}) const;
    QString trOpt(const QString &key) const;
    QWidget *pageHeader(const QString &title, const QString &subtitle = {});

    DataStore &m_data;
    QJsonObject m_i18n;
    QStackedWidget *m_stack = nullptr;

    QWidget *m_prayersPage = nullptr;
    Ui::CardGrid *m_prayerGrid = nullptr;

    QWidget *m_stepPage = nullptr;
    StepPlayer *m_player = nullptr;
    QToolButton *m_stepBack = nullptr;

    QWidget *m_positionsPage = nullptr;

    QWidget *m_aboutPage = nullptr;
    QStackedWidget *m_aboutStack = nullptr;
    Ui::ScrollPage *m_aboutListPage = nullptr;
    Ui::ScrollPage *m_aboutDetailPage = nullptr;
    QVBoxLayout *m_aboutDetailLayout = nullptr;
    QToolButton *m_aboutBack = nullptr;
};
