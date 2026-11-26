#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVector>

struct ReaderOptions {
    bool showArabic = true;
    bool showTransliteration = false;
    bool showTranslation = true;
    bool showHints = true;
    bool bigWords = false;
};

namespace Reader {

enum Kind {
    AyatKind,
    HadithKind,
};

enum Role {
    KindRole = Qt::UserRole + 1,
    NumberRole,
    ReferenceRole,
    ArabicRole,
    TransliterationRole,
    TranslationRole,
    HintsRole,
    ReferenceLabelRole,
    TafsirRole,
    InlineHintsRole,
    ShowHintsRole,
    MissingRussianRole,
    ExpandedTafsirRole,
    ExpandedHintsRole,
    SearchRole,
};

struct Row {
    Kind kind = AyatKind;
    int number = 0;
    QString reference;
    QString arabic;
    QString transliteration;
    QString translation;
    QStringList hints;
    QString referenceLabel;
    bool tafsir = false;
    bool inlineHints = false;
    bool showHints = true;
    bool missingRussian = false;
    bool expandedTafsir = false;
    bool expandedHints = false;
    QString searchText;

    QVariant value(int role) const;
};

/// Flat list of reading rows.  The views build rows from JSON and the
/// delegate paints them; keeping the model free of dataset details lets the
/// list view virtualise painting (only visible cards are laid out).
class Model : public QAbstractListModel {
    Q_OBJECT
public:
    explicit Model(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;

    void setRows(const QVector<Row> &rows);
    void appendRows(const QVector<Row> &rows);
    void setExpandedTafsir(int row, bool expanded);
    void setExpandedHints(int row, bool expanded);
    const Row &row(int row) const;
    int totalRowCount() const { return m_rows.size(); }

private:
    QVector<Row> m_rows;
};

} // namespace Reader
