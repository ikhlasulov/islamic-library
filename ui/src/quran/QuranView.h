#pragma once

#include "Common.h"
#include "reader/ReaderDelegate.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QModelIndex>
#include <QVector>
#include <QWidget>

class DataStore;
class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QListView;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;
class ReaderDelegate;
class ReaderDetailPage;

namespace Reader {
class Model;
class Filter;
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
    void buildHeader(QVBoxLayout *layout);
    void buildPages(QVBoxLayout *layout);
    void loadPreferences();
    void updateHeader();
    void rebuildRows();
    void applyFilter(bool resetScroll);
    void setTranslation(const QString &id);
    void openDetail(const QModelIndex &proxyIndex);
    void copyCurrentAyat();
    void copyAyat(const QJsonObject &ayat);
    QJsonObject ayatByNumber(int number) const;
    QString detailHtml(const QJsonObject &ayat, int suraNumber,
                       const QJsonObject &suraMeta) const;

    DataStore &m_data;
    QJsonObject m_sura;
    QJsonObject m_meta;
    QJsonObject m_detailAyat;
    int m_suraNumber = 1;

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

    QStackedWidget *m_pages = nullptr;
    QStackedWidget *m_readerStack = nullptr;
    QListView *m_list = nullptr;
    Ui::EmptyState *m_empty = nullptr;
    ReaderDetailPage *m_detail = nullptr;

    Reader::Model *m_model = nullptr;
    Reader::Filter *m_proxy = nullptr;
    ReaderDelegate *m_delegate = nullptr;

    QAction *m_showArabic = nullptr;
    QAction *m_showTranslit = nullptr;
    QAction *m_showRussian = nullptr;
    QAction *m_showHints = nullptr;
    QAction *m_bigWords = nullptr;

    QString m_translationId = QStringLiteral("saadi");
    ReaderOptions m_options;
};
