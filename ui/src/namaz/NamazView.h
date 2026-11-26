#pragma once

#include "namaz/StepPlayer.h"

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class DataStore;
class QGridLayout;
class QJsonArray;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QScrollArea;
class QStackedWidget;
class QTextBrowser;
class QToolButton;

namespace Ui {
class ScaledImageLabel;
}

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

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildPrayersPage();
    void buildStepPage();
    void buildPositionsPage();
    void buildAboutPage();
    void buildPrayerCards();
    void relayoutPrayerCards();
    void openPosition(QListWidgetItem *item);
    void openAboutSectionFromList(int listIndex);
    void updateAboutDetail(int index);
    QVector<NamazStep> resolveSteps(const QString &key);
    QVector<NamazStep> taharatSteps() const;
    QString trKey(const QString &key, const QString &fallback = {}) const;
    QWidget *header(const QString &title, const QString &subtitle = {});

    DataStore &m_data;
    QJsonObject m_i18n;
    QStackedWidget *m_stack = nullptr;

    QWidget *m_prayersPage = nullptr;
    QScrollArea *m_prayerScroll = nullptr;
    QGridLayout *m_prayerGrid = nullptr;
    QVector<QWidget *> m_prayerCards;

    QWidget *m_stepPage = nullptr;
    StepPlayer *m_player = nullptr;

    QWidget *m_positionsPage = nullptr;
    QListWidget *m_positions = nullptr;
    QWidget *m_positionPage = nullptr;
    QLabel *m_positionTitle = nullptr;
    Ui::ScaledImageLabel *m_positionImage = nullptr;
    QTextBrowser *m_positionText = nullptr;
    QToolButton *m_positionBack = nullptr;

    QWidget *m_aboutPage = nullptr;
    QStackedWidget *m_aboutStack = nullptr;
    QListWidget *m_aboutList = nullptr;
    QToolButton *m_aboutBack = nullptr;
    QLabel *m_aboutTitle = nullptr;
    QTextBrowser *m_aboutText = nullptr;
};
