#include "reader/ReaderModel.h"

#include <QModelIndex>

namespace Reader {

Model::Model(QObject *parent) : QAbstractListModel(parent) {}

int Model::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_visible;
}

bool Model::canFetchMore(const QModelIndex &parent) const {
    return !parent.isValid() && m_visible < m_rows.size();
}

void Model::fetchMore(const QModelIndex &parent) {
    if (parent.isValid() || !canFetchMore(parent)) {
        return;
    }
    const int step = m_batch > 0 ? m_batch : m_rows.size() - m_visible;
    const int last = qMin(m_visible + step, m_rows.size());
    beginInsertRows({}, m_visible, last - 1);
    m_visible = last;
    endInsertRows();
}

QVariant Model::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return row.translation.isEmpty() ? row.reference : row.translation;
    case Qt::AccessibleTextRole:
        return row.translation.isEmpty() ? row.reference
                                         : row.reference + QStringLiteral(". ") + row.translation;
    case ReferenceRole:
        return row.reference;
    case NumberRole:
        return row.number;
    case ArabicRole:
        return row.arabic;
    case TransliterationRole:
        return row.transliteration;
    case TranslationRole:
        return row.translation;
    case HintsRole:
        return row.hints;
    case SearchRole:
        return row.searchText;
    default:
        return {};
    }
}

void Model::setRows(const QVector<Row> &rows, int batch) {
    beginResetModel();
    m_rows = rows;
    m_batch = batch > 0 ? batch : 0;
    m_visible = m_batch > 0 ? qMin(m_batch, m_rows.size()) : m_rows.size();
    endResetModel();
}

const Row &Model::row(int index) const {
    static const Row empty;
    if (index < 0 || index >= m_rows.size()) {
        return empty;
    }
    return m_rows.at(index);
}

Filter::Filter(QObject *parent) : QSortFilterProxyModel(parent) {
    setDynamicSortFilter(true);
    setFilterCaseSensitivity(Qt::CaseInsensitive);
}

void Filter::setQuery(const QString &query) {
    const QString trimmed = query.trimmed();
    if (m_query == trimmed) {
        return;
    }
    m_query = trimmed;
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateFilter();
#endif
}

bool Filter::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const {
    if (m_query.isEmpty()) {
        return true;
    }
    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
    return index.data(SearchRole).toString().contains(m_query, Qt::CaseInsensitive);
}

} // namespace Reader
