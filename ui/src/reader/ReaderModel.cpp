#include "reader/ReaderModel.h"

namespace Reader {

QVariant Row::value(int role) const {
    switch (role) {
    case KindRole:
        return int(kind);
    case NumberRole:
        return number;
    case ReferenceRole:
        return reference;
    case ArabicRole:
        return arabic;
    case TransliterationRole:
        return transliteration;
    case TranslationRole:
        return translation;
    case HintsRole:
        return hints;
    case ReferenceLabelRole:
        return referenceLabel;
    case TafsirRole:
        return tafsir;
    case InlineHintsRole:
        return inlineHints;
    case ShowHintsRole:
        return showHints;
    case MissingRussianRole:
        return missingRussian;
    case ExpandedTafsirRole:
        return expandedTafsir;
    case ExpandedHintsRole:
        return expandedHints;
    case SearchRole:
        return searchText;
    default:
        return {};
    }
}

Model::Model(QObject *parent) : QAbstractListModel(parent) {}

int Model::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant Model::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    if (role == Qt::DisplayRole) {
        return m_rows.at(index.row()).reference;
    }
    return m_rows.at(index.row()).value(role);
}

void Model::setRows(const QVector<Row> &rows) {
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void Model::appendRows(const QVector<Row> &rows) {
    if (rows.isEmpty()) {
        return;
    }
    const int first = m_rows.size();
    beginInsertRows({}, first, first + rows.size() - 1);
    m_rows += rows;
    endInsertRows();
}

void Model::setExpandedTafsir(int row, bool expanded) {
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).expandedTafsir == expanded) {
        return;
    }
    m_rows[row].expandedTafsir = expanded;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, {ExpandedTafsirRole});
}

void Model::setExpandedHints(int row, bool expanded) {
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).expandedHints == expanded) {
        return;
    }
    m_rows[row].expandedHints = expanded;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, {ExpandedHintsRole});
}

const Row &Model::row(int row) const {
    static const Row empty;
    if (row < 0 || row >= m_rows.size()) {
        return empty;
    }
    return m_rows.at(row);
}

} // namespace Reader
