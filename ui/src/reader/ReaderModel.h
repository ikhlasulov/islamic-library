#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Reader {

enum Roles {
    ReferenceRole = Qt::UserRole + 1,
    NumberRole,
    ArabicRole,
    TransliterationRole,
    TranslationRole,
    HintsRole,
    SearchRole,
};

struct Row {
    QString reference;
    int number = 0;
    QString arabic;
    QString transliteration;
    QString translation;
    QStringList hints;
    QString searchText;
};

/// Flat, already-filtered list rows for the reading views.  The views build
/// rows from the JSON documents, so the model stays free of dataset details.
class Model : public QAbstractListModel {
    Q_OBJECT
public:
    explicit Model(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    /// `batch > 0` exposes only the first batch and appends more on demand;
    /// this keeps very large collections responsive.  `batch == 0` shows all
    /// rows (used for surahs, chapters and search results).
    void setRows(const QVector<Row> &rows, int batch = 0);
    int totalRowCount() const { return m_rows.size(); }
    const Row &row(int index) const;

private:
    QVector<Row> m_rows;
    int m_visible = 0;
    int m_batch = 0;
};

/// Case-insensitive search over Row::searchText.  The view decides which
/// fields contribute to searchText, so language toggles keep working.
class Filter : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit Filter(QObject *parent = nullptr);

    void setQuery(const QString &query);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString m_query;
};

} // namespace Reader
