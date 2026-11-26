#include "reader/ReaderDelegate.h"

#include "Common.h"
#include "reader/ReaderModel.h"

#include <QAbstractItemView>
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QFontInfo>
#include <QFontMetrics>
#include <QPainter>
#include <QPalette>
#include <QStyle>
#include <QTextDocument>

namespace {

qreal basePointSize() {
    const qreal size = QFontInfo(QApplication::font()).pointSizeF();
    return size > 0.0 ? size : 10.0;
}

QString pointSize(qreal value) {
    return QString::number(qMax(6.5, value), 'f', 1);
}

} // namespace

ReaderDelegate::ReaderDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

void ReaderDelegate::setOptions(const ReaderOptions &options) {
    m_options = options;
    clearCache();
}

void ReaderDelegate::clearCache() {
    m_cache.clear();
}

int ReaderDelegate::referenceHeight() const {
    return QFontMetrics(Ui::scaledFont(QApplication::font(), 0.85, true)).height();
}

int ReaderDelegate::optionsKey() const {
    return (m_options.showArabic ? 1 : 0) | (m_options.showTransliteration ? 2 : 0)
           | (m_options.showTranslation ? 4 : 0) | (m_options.showHints ? 8 : 0)
           | (m_options.bigWords ? 16 : 0);
}

QString ReaderDelegate::htmlFor(const QModelIndex &index,
                                const QStyleOptionViewItem &option) const {
    const QString arabic = index.data(Reader::ArabicRole).toString();
    const QString transliteration = index.data(Reader::TransliterationRole).toString();
    const QString translation = index.data(Reader::TranslationRole).toString();
    const QStringList hints = index.data(Reader::HintsRole).toStringList();

    const qreal base = basePointSize();
    const qreal translationScale = m_options.bigWords ? 1.2 : 1.0;
    const bool selected = option.state & QStyle::State_Selected;
    QColor muted = selected ? option.palette.color(QPalette::HighlightedText)
                            : option.palette.color(QPalette::PlaceholderText);
    muted.setAlpha(180);

    QString html;
    if (m_options.showArabic && !arabic.trimmed().isEmpty()) {
        html += QStringLiteral(
                    "<p align=\"right\" dir=\"rtl\" style=\"font-family:'%1'; "
                    "font-size:%2pt; margin:0 0 %3px 0;\">%4</p>")
                    .arg(Ui::arabicFont().family().toHtmlEscaped(),
                         pointSize(base * 1.75),
                         QString::number(Ui::Metrics::smallSpacing()),
                         arabic.toHtmlEscaped().replace(QLatin1Char('\n'),
                                                        QStringLiteral("<br>")));
    }
    if (m_options.showTransliteration && !transliteration.trimmed().isEmpty()) {
        html += QStringLiteral(
                    "<p style=\"font-style:italic; color:%1; font-size:%2pt; "
                    "margin:0 0 %3px 0;\">%4</p>")
                    .arg(muted.name(), pointSize(base * 0.93),
                         QString::number(Ui::Metrics::smallSpacing()),
                         Ui::Text::translitHtml(transliteration));
    }
    if (m_options.showTranslation && !translation.trimmed().isEmpty()) {
        html += QStringLiteral(
                    "<p style=\"font-size:%1pt; margin:0 0 %2px 0;\">%3</p>")
                    .arg(pointSize(base * translationScale),
                         QString::number(Ui::Metrics::smallSpacing()),
                         Ui::Text::escapedMultiline(translation));
    }
    if (m_options.showHints && !hints.isEmpty()) {
        html += QStringLiteral(
                    "<p style=\"color:%1; font-size:%2pt; margin:%3px 0 0 0;\">%4</p>")
                    .arg(muted.name(), pointSize(base * 0.88),
                         QString::number(Ui::Metrics::smallSpacing()),
                         QObject::tr("Подсказки: %1").arg(hints.size()));
    }
    return html;
}

QSize ReaderDelegate::documentSize(const QModelIndex &index, int width,
                                   const QStyleOptionViewItem &option) const {
    QTextDocument document;
    document.setDefaultFont(QApplication::font());
    document.setDocumentMargin(0);
    document.setHtml(htmlFor(index, option));
    document.setTextWidth(qMax(1, width));
    return QSize(width, qCeil(document.size().height()));
}

void ReaderDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                           const QModelIndex &index) const {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    opt.text.clear();

    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

    const int margin = Ui::Metrics::mediumSpacing();
    const int spacing = Ui::Metrics::smallSpacing();
    const QRect content = option.rect.adjusted(margin, margin, -margin, -margin);
    if (content.width() <= 0 || content.height() <= 0) {
        return;
    }

    const bool selected = option.state & QStyle::State_Selected;
    QColor referenceColor = selected ? option.palette.color(QPalette::HighlightedText)
                                     : option.palette.color(QPalette::PlaceholderText);

    painter->save();
    painter->setClipRect(option.rect);
    painter->setFont(Ui::scaledFont(QApplication::font(), 0.85, true));
    painter->setPen(referenceColor);
    const int refHeight = referenceHeight();
    painter->drawText(content.adjusted(0, 0, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                      index.data(Reader::ReferenceRole).toString());

    const QRect bodyRect = content.adjusted(0, refHeight + spacing, 0, 0);
    if (bodyRect.width() > 0 && bodyRect.height() > 0) {
        QTextDocument document;
        document.setDefaultFont(QApplication::font());
        document.setDocumentMargin(0);
        document.setHtml(htmlFor(index, option));
        document.setTextWidth(bodyRect.width());

        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = option.palette;
        if (selected) {
            context.palette.setColor(QPalette::Text,
                                     option.palette.color(QPalette::HighlightedText));
        }
        painter->translate(bodyRect.topLeft());
        document.documentLayout()->draw(painter, context);
        painter->translate(-bodyRect.topLeft());
    }
    painter->restore();
}

QSize ReaderDelegate::sizeHint(const QStyleOptionViewItem &option,
                               const QModelIndex &index) const {
    // option.rect may still describe the previous (wider) layout after a
    // window resize.  Measure against the view's viewport instead, and keep
    // room for the scrollbar so wrapped text can never overflow its item.
    int width = 0;
    if (option.widget) {
        if (const auto *view = qobject_cast<const QAbstractItemView *>(option.widget)) {
            width = view->viewport()->width()
                    - view->style()->pixelMetric(QStyle::PM_ScrollBarExtent,
                                                 nullptr, view);
        } else {
            width = option.widget->width();
        }
    }
    if (width <= 0) {
        width = option.rect.width();
    }
    if (width <= 0) {
        width = 640;
    }
    const int contentWidth = qMax(1, width - 2 * Ui::Metrics::mediumSpacing());

    const QString key = QStringLiteral("%1:%2:%3:%4")
                            .arg(index.row())
                            .arg(contentWidth)
                            .arg(optionsKey())
                            .arg(index.data(Reader::ReferenceRole).toString());
    const auto cached = m_cache.constFind(key);
    if (cached != m_cache.constEnd()) {
        return cached.value();
    }

    const QSize document = documentSize(index, contentWidth, option);
    const int height = 2 * Ui::Metrics::mediumSpacing() + referenceHeight()
                       + Ui::Metrics::smallSpacing() + document.height();
    const QSize hint(contentWidth + 2 * Ui::Metrics::mediumSpacing(), height);
    m_cache.insert(key, hint);
    return hint;
}
