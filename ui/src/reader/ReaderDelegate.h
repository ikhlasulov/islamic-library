#pragma once

#include <QHash>
#include <QStyledItemDelegate>

struct ReaderOptions {
    bool showArabic = true;
    bool showTransliteration = false;
    bool showTranslation = true;
    bool showHints = true;
    bool bigWords = false;
};

/// Draws one reading row: reference, Arabic text, optional transliteration
/// and translation.  Selection and hover come from QStyle so Breeze and
/// Union themes keep control of the item background.
class ReaderDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit ReaderDelegate(QObject *parent = nullptr);

    void setOptions(const ReaderOptions &options);
    const ReaderOptions &options() const { return m_options; }
    void clearCache();

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

private:
    QString htmlFor(const QModelIndex &index, const QStyleOptionViewItem &option) const;
    QSize documentSize(const QModelIndex &index, int width,
                       const QStyleOptionViewItem &option) const;
    int referenceHeight() const;
    int optionsKey() const;

    ReaderOptions m_options;
    mutable QHash<QString, QSize> m_cache;
};
