#include "reader/ReaderDelegates.h"

#include "Common.h"

#include <QAbstractItemView>
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QFontInfo>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QStyle>
#include <QTextDocument>

#include <cmath>

namespace Reader {

namespace {

constexpr int OuterMargin = 10;
constexpr int CardPadding = 14;
constexpr int HeaderHeight = 24;
constexpr int ActionHeight = 22;
constexpr int BlockGap = 8;
constexpr int ChapterWidth = 250;
constexpr int ChapterHeight = 112;

qreal basePointSize() {
    const qreal size = QFontInfo(QApplication::font()).pointSizeF();
    return size > 0.0 ? size : 10.0;
}

QString configPt(qreal value) {
    return QString::number(qMax(6.5, value), 'f', 1);
}

QString htmlMultiline(const QString &text) {
    return text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

QString mutedHex(const QPalette &palette) {
    return palette.color(QPalette::PlaceholderText).name();
}

QString normalHex(const QPalette &palette) {
    return palette.color(QPalette::Text).name();
}

int textHeight(const QString &html, const QFont &font, int width) {
    QTextDocument document;
    document.setDefaultFont(font);
    document.setDocumentMargin(0);
    QTextOption textOption = document.defaultTextOption();
    textOption.setTextDirection(Qt::LeftToRight);
    document.setDefaultTextOption(textOption);
    document.setHtml(html);
    document.setTextWidth(qMax(1, width));
    return qCeil(document.size().height());
}

void drawHtml(QPainter *painter, const QString &html, const QFont &font,
              const QRect &rect, const QPalette &palette) {
    if (html.trimmed().isEmpty() || rect.width() <= 0 || rect.height() <= 0) {
        return;
    }
    QTextDocument document;
    document.setDefaultFont(font);
    document.setDocumentMargin(0);
    QTextOption textOption = document.defaultTextOption();
    textOption.setTextDirection(Qt::LeftToRight);
    document.setDefaultTextOption(textOption);
    document.setHtml(html);
    document.setTextWidth(rect.width());

    QAbstractTextDocumentLayout::PaintContext context;
    context.palette = palette;
    context.clip = QRectF(0, 0, rect.width(), rect.height());

    painter->save();
    painter->translate(rect.topLeft());
    painter->setClipRect(QRectF(0, 0, rect.width(), rect.height()));
    document.documentLayout()->draw(painter, context);
    painter->restore();
}

int availableWidth(const QStyleOptionViewItem &option) {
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
    return width;
}

QString optionsKey(const ReaderOptions &options) {
    return QStringLiteral("%1%2%3%4%5")
        .arg(options.showArabic ? 1 : 0)
        .arg(options.showTransliteration ? 1 : 0)
        .arg(options.showTranslation ? 1 : 0)
        .arg(options.showHints ? 1 : 0)
        .arg(options.bigWords ? 1 : 0);
}

void paintCard(QPainter *painter, const QRect &card, const QStyleOptionViewItem &option) {
    QColor border = option.palette.color(QPalette::Mid);
    if (option.state & QStyle::State_MouseOver) {
        border = option.palette.color(QPalette::Highlight);
        border.setAlpha(160);
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(border, 1));
    painter->setBrush(option.palette.brush(QPalette::AlternateBase));
    const QRectF rounded = QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5);
    painter->drawRoundedRect(rounded, 6, 6);
    painter->restore();
}

void paintBadge(QPainter *painter, const QRect &rect, const QString &text,
                const QStyleOptionViewItem &option) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(option.palette.brush(QPalette::Button));
    painter->drawRoundedRect(rect, 4, 4);
    painter->setFont(Ui::monoFont(0.82, true));
    painter->setPen(option.palette.color(QPalette::PlaceholderText));
    painter->drawText(rect, Qt::AlignCenter, text);
    painter->restore();
}

void paintIcon(QPainter *painter, const QRect &rect, const QIcon &icon) {
    if (!icon.isNull()) {
        icon.paint(painter, rect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);
    }
}

int detailWidth(const QString &text) {
    return 16 + 6 + QFontMetrics(Ui::scaledFont(QApplication::font(), 0.9))
                        .horizontalAdvance(text) + 4;
}

void paintAction(QPainter *painter, const QRect &rect, const QString &text,
                 const QIcon &icon, const QStyleOptionViewItem &option) {
    painter->save();
    painter->setFont(Ui::scaledFont(QApplication::font(), 0.9));
    painter->setPen(option.palette.color(QPalette::PlaceholderText));
    int x = rect.left();
    if (!icon.isNull()) {
        const QRect iconRect(x, rect.center().y() - 8, 16, 16);
        icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);
        x += 22;
    }
    painter->drawText(QRect(x, rect.top(), rect.right() - x, rect.height()),
                      Qt::AlignLeft | Qt::AlignVCenter, text);
    painter->restore();
}

struct Block {
    QRect rect;
    QString html;
    QFont font;
    bool box = false;
};

struct Hit {
    QRect rect;
    Action action = Action::None;
};

struct Layout {
    QRect card;
    QVector<Block> blocks;
    QVector<Hit> hits;
    int height = 0;
};

QString translationHtml(const QString &text, const QString &color, qreal size,
                        bool italic) {
    if (text.trimmed().isEmpty()) {
        return {};
    }
    return QStringLiteral("<p style=\"margin:0; color:%1; font-size:%2pt;%3\">%4</p>")
        .arg(color, configPt(size), italic ? QStringLiteral(" font-style:italic;")
                                           : QString(),
             htmlMultiline(text));
}

QString hintsHtml(const QStringList &hints, const QPalette &palette, qreal size,
                  bool arrow) {
    QStringList lines;
    for (const QString &hint : hints) {
        lines << QStringLiteral("%1%2")
                     .arg(arrow ? QStringLiteral("→ ") : QString(),
                          htmlMultiline(hint));
    }
    return QStringLiteral("<p style=\"margin:0; color:%1; font-size:%2pt; "
                          "font-style:italic;\">%3</p>")
        .arg(mutedHex(palette), configPt(size), lines.join(QStringLiteral("<br>")));
}

QString mainBodyHtml(const QModelIndex &index, const ReaderOptions &options,
                     const QPalette &palette) {
    const qreal base = basePointSize();
    QString html;

    const QString arabic = index.data(ArabicRole).toString();
    if (options.showArabic && !arabic.trimmed().isEmpty()) {
        html += QStringLiteral("<p align=\"right\" "
                               "style=\"margin:0 0 10px 0;\">"
                               "<span style=\"font-family:'%1'; font-size:%2pt;\">%3"
                               "</span></p>")
                    .arg(Ui::arabicFont().family().toHtmlEscaped(),
                         configPt(base * 1.85), htmlMultiline(arabic));
    }

    const QString translit = index.data(TransliterationRole).toString();
    if (options.showTransliteration && !translit.trimmed().isEmpty()) {
        html += QStringLiteral("<p style=\"margin:0 0 8px 0; color:%1; "
                               "font-size:%2pt; font-style:italic;\">%3</p>")
                    .arg(mutedHex(palette), configPt(base * 0.93),
                         Ui::Text::translitHtml(translit));
    }

    const bool tafsir = index.data(TafsirRole).toBool();
    if (options.showTranslation && !tafsir) {
        const QString translation = index.data(TranslationRole).toString();
        if (!translation.trimmed().isEmpty()) {
            html += translationHtml(
                translation, normalHex(palette),
                base * (options.bigWords ? 1.2 : 1.0), false);
        }
    }

    const bool inlineHints = index.data(InlineHintsRole).toBool();
    const QStringList hints = index.data(HintsRole).toStringList();
    if (inlineHints && options.showHints && !hints.isEmpty()) {
        if (!html.isEmpty()) {
            html += QStringLiteral("<p style=\"margin:8px 0 0 0; border-top:1px "
                                   "solid %1;\"></p>")
                        .arg(mutedHex(palette));
        }
        html += hintsHtml(hints, palette, base * 0.88, true);
    }
    return html;
}

Layout computeAyatLayout(const QStyleOptionViewItem &option,
                         const QModelIndex &index, int width,
                         const ReaderOptions &options) {
    Layout layout;
    const qreal base = basePointSize();
    const QPalette &palette = option.palette;
    const int cardWidth = qMin(1120, qMax(280, width - 2 * OuterMargin));
    const int cardX = (width - cardWidth) / 2;
    const int contentWidth = cardWidth - 2 * CardPadding;
    const int left = cardX + CardPadding;
    int y = OuterMargin + CardPadding;

    layout.card = QRect(cardX, OuterMargin, cardWidth, 1);

    const int copySize = 22;
    const QRect copyRect(cardX + cardWidth - CardPadding - copySize, y,
                         copySize, copySize);
    const QString detailText = QObject::tr("Подробнее");
    const int detailW = detailWidth(detailText);
    const QRect detailRect(copyRect.left() - 6 - detailW, y, detailW, 22);
    const QRect refRect(left, y + 2, qMin(90, contentWidth / 3), 18);
    layout.hits.append({copyRect, Action::Copy});
    layout.hits.append({detailRect, Action::Detail});
    y += HeaderHeight + BlockGap;

    const QString mainHtml = mainBodyHtml(index, options, palette);
    if (!mainHtml.trimmed().isEmpty()) {
        const int height = textHeight(mainHtml, QApplication::font(), contentWidth);
        layout.blocks.append({QRect(left, y, contentWidth, height), mainHtml,
                              QApplication::font(), false});
        y += height + BlockGap;
    }

    const bool tafsir = index.data(TafsirRole).toBool();
    const bool expandedTafsir = index.data(ExpandedTafsirRole).toBool();
    if (options.showTranslation && tafsir) {
        const QRect toggle(left, y, contentWidth, ActionHeight);
        layout.hits.append({toggle, Action::ToggleTafsir});
        y += ActionHeight + BlockGap;
        if (expandedTafsir) {
            QString text = index.data(TranslationRole).toString();
            if (text.trimmed().isEmpty()) {
                text = QObject::tr("Тафсир для этого аята отсутствует.");
            }
            const QString html = translationHtml(
                text, normalHex(palette), base * (options.bigWords ? 1.2 : 1.0),
                false);
            const int innerWidth = contentWidth - 20;
            const int boxHeight = textHeight(html, QApplication::font(), innerWidth) + 20;
            layout.blocks.append({QRect(left, y, contentWidth, boxHeight), html,
                                  QApplication::font(), true});
            y += boxHeight + BlockGap;
        }
    }

    const bool inlineHints = index.data(InlineHintsRole).toBool();
    const QStringList hints = index.data(HintsRole).toStringList();
    const bool expandedHints = index.data(ExpandedHintsRole).toBool();
    if (!hints.isEmpty() && !(inlineHints && options.showHints)
        && (inlineHints || options.showHints)) {
        const QRect toggle(left, y, contentWidth, ActionHeight);
        layout.hits.append({toggle, Action::ToggleHints});
        y += ActionHeight + BlockGap;
        if (expandedHints) {
            const QString html = hintsHtml(hints, palette, base * 0.9, false);
            const int innerWidth = contentWidth - 20;
            const int boxHeight = textHeight(html, QApplication::font(), innerWidth) + 20;
            layout.blocks.append({QRect(left, y, contentWidth, boxHeight), html,
                                  QApplication::font(), true});
            y += boxHeight + BlockGap;
        }
    }

    layout.card.setHeight(qMax(HeaderHeight + 2 * CardPadding, y - OuterMargin + CardPadding));
    layout.height = layout.card.height() + 2 * OuterMargin;
    return layout;
}

Layout computeHadithLayout(const QStyleOptionViewItem &option,
                           const QModelIndex &index, int width,
                           const ReaderOptions &options) {
    Layout layout;
    const QPalette &palette = option.palette;
    const int cardWidth = qMin(1120, qMax(280, width - 2 * OuterMargin));
    const int cardX = (width - cardWidth) / 2;
    const int contentWidth = cardWidth - 2 * CardPadding;
    const int left = cardX + CardPadding;
    int y = OuterMargin + CardPadding;

    layout.card = QRect(cardX, OuterMargin, cardWidth, 1);

    const QString detailText = QObject::tr("Подробнее");
    const int detailW = detailWidth(detailText);
    const QRect detailRect(cardX + cardWidth - CardPadding - detailW, y, detailW, 22);
    const QRect refRect(left, y + 2, qMin(110, contentWidth / 3), 18);
    layout.hits.append({detailRect, Action::Detail});
    y += HeaderHeight + BlockGap;

    const qreal base = basePointSize();
    QString html;
    const QString arabic = index.data(ArabicRole).toString();
    if (options.showArabic && !arabic.trimmed().isEmpty()) {
        html += QStringLiteral("<p align=\"right\" "
                               "style=\"margin:0 0 10px 0;\">"
                               "<span style=\"font-family:'%1'; font-size:%2pt;\">%3"
                               "</span></p>")
                    .arg(Ui::arabicFont().family().toHtmlEscaped(),
                         configPt(base * 1.55), htmlMultiline(arabic));
    }
    const QString translation = index.data(TranslationRole).toString();
    if (options.showTranslation && !translation.trimmed().isEmpty()) {
        html += translationHtml(translation, normalHex(palette), base, false);
    }
    if (html.trimmed().isEmpty() && arabic.trimmed().isEmpty()
        && translation.trimmed().isEmpty()) {
        html = QStringLiteral("<p style=\"margin:0; color:%1; font-size:%2pt; "
                              "font-style:italic;\">%3</p>")
                   .arg(mutedHex(palette), configPt(base * 0.95),
                        QObject::tr("Текст хадиса недоступен в источнике данных. "
                                    "Эта запись присутствует в нумерации сборника, "
                                    "но не имеет основного текста."));
    }
    const int bodyHeight = textHeight(html, QApplication::font(), contentWidth);
    layout.blocks.append({QRect(left, y, contentWidth, bodyHeight), html,
                          QApplication::font(), false});
    y += bodyHeight + BlockGap;

    const int footerHeight = 20;
    layout.blocks.append({QRect(left, y, contentWidth, footerHeight), {}, 
                          QApplication::font(), false});
    layout.card.setHeight(qMax(HeaderHeight + 2 * CardPadding,
                               y + footerHeight + CardPadding - OuterMargin));
    layout.height = layout.card.height() + 2 * OuterMargin;
    return layout;
}

} // namespace

Delegate::Delegate(QObject *parent) : QStyledItemDelegate(parent) {}

void Delegate::setOptions(const ReaderOptions &options) {
    m_options = options;
    clearCache();
}

void Delegate::clearCache() {
    m_sizeCache.clear();
}

AyatCardDelegate::AyatCardDelegate(QObject *parent) : Delegate(parent) {}

QSize AyatCardDelegate::sizeHint(const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const {
    const int width = availableWidth(option);
    const QString key = QStringLiteral("ayat:%1:%2:%3:%4:%5")
                            .arg(index.row())
                            .arg(width)
                            .arg(optionsKey(m_options))
                            .arg(index.data(ExpandedTafsirRole).toBool() ? 1 : 0)
                            .arg(index.data(ExpandedHintsRole).toBool() ? 1 : 0);
    if (const auto it = m_sizeCache.constFind(key); it != m_sizeCache.constEnd()) {
        return it.value();
    }
    QStyleOptionViewItem opt(option);
    opt.rect = QRect(0, 0, width, 1);
    const Layout layout = computeAyatLayout(opt, index, width, m_options);
    const QSize size(width, layout.height);
    m_sizeCache.insert(key, size);
    return size;
}

void AyatCardDelegate::paint(QPainter *painter,
                             const QStyleOptionViewItem &option,
                             const QModelIndex &index) const {
    const int width = option.rect.width();
    const Layout layout = computeAyatLayout(option, index, width, m_options);

    painter->save();
    painter->translate(option.rect.topLeft());
    paintCard(painter, layout.card, option);

    const QRect card = layout.card;
    const int left = card.left() + CardPadding;
    const int right = card.right() - CardPadding;
    paintBadge(painter,
               QRect(left, card.top() + CardPadding + 2,
                     QFontMetrics(Ui::monoFont(0.82, true))
                             .horizontalAdvance(index.data(ReferenceLabelRole).toString()) + 14,
                     18),
               index.data(ReferenceLabelRole).toString(), option);

    QString detailText = QObject::tr("Подробнее");
    const int detailW = detailWidth(detailText);
    const QRect detailRect(right - detailW, card.top() + CardPadding, detailW, 22);
    paintAction(painter, detailRect, detailText,
                Ui::icon({QStringLiteral("dialog-information")}), option);
    const QRect copyRect(right - detailW - 6 - 22, card.top() + CardPadding, 22, 22);
    paintIcon(painter, copyRect,
              Ui::icon({QStringLiteral("edit-copy")}));

    for (const Block &block : layout.blocks) {
        if (block.box) {
            QColor border = option.palette.color(QPalette::Mid);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(border, 1));
            painter->setBrush(option.palette.brush(QPalette::Button));
            painter->drawRoundedRect(QRectF(block.rect).adjusted(0.5, 0.5, -0.5, -0.5),
                                     5, 5);
            painter->restore();
            drawHtml(painter, block.html, block.font,
                     block.rect.adjusted(10, 10, -10, -10), option.palette);
        } else if (!block.html.isEmpty()) {
            drawHtml(painter, block.html, block.font, block.rect, option.palette);
        }
    }

    // Toggle labels (the hit rectangles are computed in the same pass).
    for (const Hit &hit : layout.hits) {
        if (hit.action == Action::ToggleTafsir) {
            const bool expanded = index.data(ExpandedTafsirRole).toBool();
            paintAction(painter, hit.rect,
                        QObject::tr("Открыть тафсир Ибн Касира"),
                        Ui::icon({expanded ? QStringLiteral("go-up")
                                           : QStringLiteral("go-down")}),
                        option);
        } else if (hit.action == Action::ToggleHints) {
            const bool expanded = index.data(ExpandedHintsRole).toBool();
            const int count = index.data(HintsRole).toStringList().size();
            paintAction(painter, hit.rect,
                        QObject::tr("Подсказка / дополнение (%1)").arg(count),
                        Ui::icon({expanded ? QStringLiteral("go-down")
                                           : QStringLiteral("go-next")}),
                        option);
        }
    }
    painter->restore();
}

Action AyatCardDelegate::actionAt(const QStyleOptionViewItem &option,
                                  const QModelIndex &index,
                                  const QPoint &position) const {
    const Layout layout =
        computeAyatLayout(option, index, option.rect.width(), m_options);
    const QPoint local = position - option.rect.topLeft();
    for (const Hit &hit : layout.hits) {
        if (hit.rect.contains(local)) {
            return hit.action;
        }
    }
    return Action::None;
}

HadithCardDelegate::HadithCardDelegate(QObject *parent) : Delegate(parent) {}

QSize HadithCardDelegate::sizeHint(const QStyleOptionViewItem &option,
                                   const QModelIndex &index) const {
    const int width = availableWidth(option);
    const QString key = QStringLiteral("hadith:%1:%2:%3")
                            .arg(index.row())
                            .arg(width)
                            .arg(optionsKey(m_options));
    if (const auto it = m_sizeCache.constFind(key); it != m_sizeCache.constEnd()) {
        return it.value();
    }
    QStyleOptionViewItem opt(option);
    opt.rect = QRect(0, 0, width, 1);
    const Layout layout = computeHadithLayout(opt, index, width, m_options);
    const QSize size(width, layout.height);
    m_sizeCache.insert(key, size);
    return size;
}

void HadithCardDelegate::paint(QPainter *painter,
                               const QStyleOptionViewItem &option,
                               const QModelIndex &index) const {
    const int width = option.rect.width();
    const Layout layout = computeHadithLayout(option, index, width, m_options);

    painter->save();
    painter->translate(option.rect.topLeft());
    paintCard(painter, layout.card, option);
    const QRect card = layout.card;
    const int left = card.left() + CardPadding;
    const int right = card.right() - CardPadding;
    paintBadge(painter,
               QRect(left, card.top() + CardPadding + 2,
                     QFontMetrics(Ui::monoFont(0.82, true))
                             .horizontalAdvance(index.data(ReferenceLabelRole).toString()) + 14,
                     18),
               index.data(ReferenceLabelRole).toString(), option);
    const QString detailText = QObject::tr("Подробнее");
    const int detailW = detailWidth(detailText);
    paintAction(painter,
                QRect(right - detailW, card.top() + CardPadding, detailW, 22),
                detailText, Ui::icon({QStringLiteral("dialog-information")}), option);

    for (const Block &block : layout.blocks) {
        if (!block.html.isEmpty()) {
            drawHtml(painter, block.html, block.font, block.rect, option.palette);
        }
    }

    // Footer separator and reference.
    const Block &footer = layout.blocks.last();
    const QRect footerRect = footer.rect;
    painter->save();
    painter->setPen(QPen(option.palette.color(QPalette::Mid), 1));
    painter->drawLine(footerRect.left(), footerRect.top() - 4,
                      footerRect.right(), footerRect.top() - 4);
    painter->setFont(Ui::scaledFont(QApplication::font(), 0.82));
    painter->setPen(option.palette.color(QPalette::PlaceholderText));
    QString footerText = index.data(ReferenceRole).toString();
    if (index.data(MissingRussianRole).toBool()) {
        footerText += QStringLiteral("    ") + QObject::tr("Русский перевод для номера не найден");
    }
    painter->drawText(footerRect, Qt::AlignLeft | Qt::AlignVCenter, footerText);
    painter->restore();
    painter->restore();
}

Action HadithCardDelegate::actionAt(const QStyleOptionViewItem &option,
                                    const QModelIndex &index,
                                    const QPoint &position) const {
    const Layout layout =
        computeHadithLayout(option, index, option.rect.width(), m_options);
    const QPoint local = position - option.rect.topLeft();
    for (const Hit &hit : layout.hits) {
        if (hit.rect.contains(local)) {
            return hit.action;
        }
    }
    return Action::None;
}

ChapterDelegate::ChapterDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

QSize ChapterDelegate::sizeHint(const QStyleOptionViewItem &option,
                                const QModelIndex &index) const {
    Q_UNUSED(option);
    Q_UNUSED(index);
    return {ChapterWidth, ChapterHeight};
}

void ChapterDelegate::paint(QPainter *painter,
                            const QStyleOptionViewItem &option,
                            const QModelIndex &index) const {
    const QRect cell = option.rect.adjusted(4, 4, -4, -4);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QColor border = option.palette.color(QPalette::Mid);
    if (option.state & QStyle::State_MouseOver) {
        border = option.palette.color(QPalette::Highlight);
        border.setAlpha(160);
    }
    painter->setPen(QPen(border, 1));
    painter->setBrush(option.palette.brush(QPalette::AlternateBase));
    painter->drawRoundedRect(QRectF(cell).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    painter->restore();

    const int left = cell.left() + 12;
    const int right = cell.right() - 12;
    const int width = right - left;
    const QString number = QStringLiteral("%1.").arg(index.data(NumberRole).toInt());
    const QString name = index.data(ReferenceRole).toString();
    const qreal base = basePointSize();
    const QString titleHtml = QStringLiteral(
        "<span style=\"font-family:'%1'; font-size:%2pt; color:%3;\">%4</span> "
        "<span style=\"font-size:%5pt; font-weight:600;\">%6</span>")
        .arg(Ui::monoFont().family().toHtmlEscaped(), configPt(base * 0.82),
             mutedHex(option.palette), number, configPt(base * 0.95),
             name.toHtmlEscaped());
    drawHtml(painter, titleHtml, QApplication::font(),
             QRect(left, cell.top() + 12, width, 44), option.palette);

    const QString arabic = index.data(ArabicRole).toString();
    if (!arabic.isEmpty()) {
        painter->save();
        painter->setFont(Ui::arabicFont(0.95));
        painter->setPen(option.palette.color(QPalette::PlaceholderText));
        painter->drawText(QRect(left, cell.top() + 58, width, 18),
                          Qt::AlignLeft | Qt::AlignVCenter, arabic);
        painter->restore();
    }

    painter->save();
    painter->setFont(Ui::scaledFont(QApplication::font(), 0.82));
    painter->setPen(option.palette.color(QPalette::PlaceholderText));
    painter->drawText(QRect(left, cell.bottom() - 28, width, 18),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      index.data(ReferenceLabelRole).toString());
    painter->restore();
}

CardListView::CardListView(QWidget *parent) : QListView(parent) {
    setFrameShape(QFrame::NoFrame);
    setSelectionMode(QAbstractItemView::NoSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setUniformItemSizes(false);
    setResizeMode(QListView::Adjust);
    setMouseTracking(true);
    setBackgroundRole(QPalette::Base);
    viewport()->setBackgroundRole(QPalette::Base);
    viewport()->setAutoFillBackground(true);
}

void CardListView::setCardDelegate(Delegate *delegate) {
    m_cardDelegate = delegate;
}

void CardListView::relayoutItems() {
    scheduleDelayedItemsLayout();
    viewport()->update();
}

void CardListView::mouseReleaseEvent(QMouseEvent *event) {
    const QModelIndex index = indexAt(event->pos());
    if (index.isValid() && m_cardDelegate) {
        QStyleOptionViewItem option;
        initViewItemOption(&option);
        option.rect = visualRect(index);
        const Action action = m_cardDelegate->actionAt(option, index, event->pos());
        if (action == Action::Copy && copyRequested) {
            copyRequested(index);
            event->accept();
            return;
        }
        if (action == Action::Detail && detailRequested) {
            detailRequested(index);
            event->accept();
            return;
        }
        if (action != Action::None && actionRequested) {
            actionRequested(index, action);
            event->accept();
            return;
        }
    }
    QListView::mouseReleaseEvent(event);
}

} // namespace Reader
