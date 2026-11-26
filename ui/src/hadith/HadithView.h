#pragma once

#include "Common.h"
#include "reader/ReaderDelegate.h"

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class DataStore;
class QCheckBox;
class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QModelIndex;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;
class ReaderDetailPage;

namespace Reader {
class Model;
class Filter;
} // namespace Reader

class HadithView : public QWidget {
    Q_OBJECT
public:
    explicit HadithView(DataStore &data, QWidget *parent = nullptr);

    void showCollection(const QString &id);
    void showChapter(int id);
    QString collectionId() const { return m_id; }
    void focusSearch();

signals:
    void collectionChanged(const QString &id);
    void statusMessage(const QString &message);

private:
    enum class BasePage { Overview, Chapter, All };

    void buildHeader(QVBoxLayout *layout);
    void buildPages(QVBoxLayout *layout);
    void loadPreferences();
    void updateHeader();
    void rebuildOverview();
    void rebuildModel();
    void openChapter(int id);
    void showAll();
    void backToOverview();
    void applySearch();
    void openDetail(const QModelIndex &proxyIndex);
    void copyCurrentRow();
    void copyRow(const QJsonObject &row);
    QList<QJsonObject> chapterRows(int id) const;
    QString displayName() const;
    QString detailHtml(const QJsonObject &row, const QString &collectionName) const;
    QString copyText(const QJsonObject &row) const;

    DataStore &m_data;
    QString m_id;
    QJsonObject m_meta;
    QJsonObject m_collection;
    QJsonObject m_detailRow;
    QVector<QJsonObject> m_rows;
    QVector<QJsonObject> m_baseRows;
    int m_chapter = 0;
    BasePage m_basePage = BasePage::Overview;
    bool m_searchActive = false;

    QWidget *m_header = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_arabicTitle = nullptr;
    QLabel *m_metaLabel = nullptr;
    QToolButton *m_back = nullptr;
    QCheckBox *m_showArabic = nullptr;
    QCheckBox *m_showRussian = nullptr;
    QPushButton *m_readAll = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_resultLabel = nullptr;

    QStackedWidget *m_pages = nullptr;
    QListWidget *m_overview = nullptr;
    QWidget *m_readerPage = nullptr;
    QStackedWidget *m_readerStack = nullptr;
    QListView *m_list = nullptr;
    Ui::EmptyState *m_empty = nullptr;
    ReaderDetailPage *m_detail = nullptr;

    Reader::Model *m_model = nullptr;
    Reader::Filter *m_proxy = nullptr;
    ReaderDelegate *m_delegate = nullptr;
    QTimer *m_searchTimer = nullptr;
};
