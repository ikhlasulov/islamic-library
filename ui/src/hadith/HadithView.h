#pragma once

#include "Common.h"
#include "reader/ReaderModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QVector>
#include <QWidget>

class DataStore;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QVBoxLayout;
class QModelIndex;

namespace Reader {
class CardListView;
class ChapterDelegate;
class HadithCardDelegate;
class Model;
} // namespace Reader

class HadithView : public QWidget {
    Q_OBJECT
public:
    explicit HadithView(DataStore &data, QWidget *parent = nullptr);

    void showCollection(const QString &id);
    void showOverview();
    void showChapter(int id);
    QString collectionId() const { return m_id; }
    void focusSearch();

signals:
    void collectionChanged(const QString &id);
    void statusMessage(const QString &message);

private:
    enum class BasePage { Overview, Chapter, All };

    void buildHeader(QVBoxLayout *root);
    void buildOverviewPage();
    void buildReaderPage();
    void loadPreferences();
    void updateHeader();
    void rebuildView(bool resetVisible = true);
    void rebuildOverview();
    void rebuildReader(bool resetVisible);
    void openChapter(int id);
    void showAll();
    void backToOverview();
    void applySearch();
    void openDetailIndex(const QModelIndex &index);
    void ensureRows();
    QVector<QJsonObject> chapterRows(int id) const;
    QVector<QJsonObject> searchRows() const;
    QVector<QJsonObject> visibleRows() const;
    Reader::Row makeRow(const QJsonObject &row) const;
    Reader::Row makeChapterRow(const QJsonObject &section) const;
    int totalRowsForView() const;
    QString displayName() const;

    DataStore &m_data;
    QString m_id;
    QJsonObject m_meta;
    QJsonObject m_collection;
    QJsonArray m_sections;
    QVector<QJsonObject> m_rows;
    bool m_rowsLoaded = false;
    bool m_hasRussian = false;
    int m_chapter = 0;
    BasePage m_basePage = BasePage::Overview;
    bool m_searchActive = false;
    int m_visibleCount = 0;
    int m_scrollPosition = 0;

    QLabel *m_title = nullptr;
    QLabel *m_arabicTitle = nullptr;
    QLabel *m_metaLabel = nullptr;
    QCheckBox *m_showArabic = nullptr;
    QCheckBox *m_showRussian = nullptr;
    QPushButton *m_readAll = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_resultLabel = nullptr;
    QStackedWidget *m_contentStack = nullptr;

    Reader::CardListView *m_chapterList = nullptr;
    Reader::Model *m_chapterModel = nullptr;
    Reader::ChapterDelegate *m_chapterDelegate = nullptr;

    Reader::CardListView *m_readerList = nullptr;
    Reader::Model *m_readerModel = nullptr;
    Reader::HadithCardDelegate *m_readerDelegate = nullptr;
    QLabel *m_readerSummary = nullptr;
    QPushButton *m_loadMore = nullptr;
    QTimer *m_searchTimer = nullptr;
};
