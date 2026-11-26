#pragma once

#include "Common.h"
#include "reader/ReaderModel.h"

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class DataStore;
class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;
class QModelIndex;

namespace Reader {
enum class Action;
class AyatCardDelegate;
class CardListView;
} // namespace Reader

class QuranView : public QWidget {
    Q_OBJECT
public:
    explicit QuranView(DataStore &data, QWidget *parent = nullptr);

    void showSura(int number);
    int suraNumber() const { return m_suraNumber; }
    void focusSearch();

signals:
    void suraChanged(int number);
    void statusMessage(const QString &message);

private:
    void buildHeader(QVBoxLayout *root);
    void loadPreferences();
    void updateHeader();
    void rebuildModel(bool resetVisible);
    void updateResultLabel();
    void updateBar();
    void setTranslation(const QString &id);
    void openDetail(const QJsonObject &ayat);
    void copyRow(const Reader::Row &row);
    void copyIndex(const QModelIndex &index);
    void toggleRow(const QModelIndex &index, Reader::Action action);
    QJsonObject ayatByNumber(int number) const;
    Reader::Row makeRow(const QJsonObject &ayat, int index) const;
    QString referenceText(int number) const;

    DataStore &m_data;
    QJsonObject m_sura;
    QJsonObject m_meta;
    QVector<QJsonObject> m_ayats;
    QVector<Reader::Row> m_filtered;
    int m_suraNumber = 1;
    int m_visibleCount = 0;

    QWidget *m_header = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_arabicTitle = nullptr;
    QLabel *m_metaLabel = nullptr;
    QLabel *m_resultLabel = nullptr;
    QToolButton *m_previous = nullptr;
    QToolButton *m_next = nullptr;
    QComboBox *m_translation = nullptr;
    QLineEdit *m_search = nullptr;
    QToolButton *m_settings = nullptr;

    QStackedWidget *m_listStack = nullptr;
    Reader::CardListView *m_list = nullptr;
    Ui::EmptyState *m_empty = nullptr;
    Reader::Model *m_model = nullptr;
    Reader::AyatCardDelegate *m_delegate = nullptr;
    QPushButton *m_loadMore = nullptr;
    QPushButton *m_bottomPrevious = nullptr;
    QPushButton *m_bottomNext = nullptr;

    QAction *m_showArabic = nullptr;
    QAction *m_showTranslit = nullptr;
    QAction *m_showRussian = nullptr;
    QAction *m_showHints = nullptr;
    QAction *m_bigWords = nullptr;

    QString m_translationId = QStringLiteral("saadi");
    ReaderOptions m_options;
};
